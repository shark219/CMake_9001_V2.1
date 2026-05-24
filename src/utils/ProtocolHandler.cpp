// 文件路径: src/utils/ProtocolHandler.cpp

#include "utils/ProtocolHandler.h"
#include "utils/get.h" // 需要 get_cpuOccupy
#include <iostream>
#include <string.h>
#include <stdio.h>
#include <sys/time.h>

// 引用外部全局变量，这在最终重构中也应该被消除
//extern std::string id, net_id, mac, Isr_mac;
//extern char communicate_status[];
//extern communicaManage* CM;

// 构造函数
ProtocolHandler::ProtocolHandler(const std::string& mn_code, const std::string& password)
    : m_mn_code(mn_code),
    m_password(password),
    m_st("26"),       // 系统编码: 海水质量监测
    m_cn("2011"),     // 命令编码: 取污染物实时数据
    m_flag("4")       // 拆分包标志: 不分包
{
}

ProtocolHandler::~ProtocolHandler() {}

// 核心功能：构建HJ212数据包
std::string ProtocolHandler::build_hj212_packet(const float sensor_data[], const std::string& gps_lat, const std::string& gps_lon)
{
    unsigned char data_segment[2048] = { 0 };

    // 数据前缀编码 (硬编码)
    char sensor_temper1_code[] = "w01010", sensor_rongO_code[] = "w01009", sensor_NH_code[] = "w21003",
        sensor_Cu_code[] = "w20138", sensor_Cd_code[] = "w20143", sensor_lanlz_code[] = "w00003",
        sensor_yels_code[] = "w00004", sensor_diandl_code[] = "w01014", sensor_TDS_code[] = "w01006",
        sensor_Humid_1_code[] = "a01002", sensor_tempAir_code[] = "q00005", sensor_CO2_code[] = "a05001",
        sensor_Light_1_code[] = "a01004", sensor_NH3_code[] = "a21001", sensor_depth_code[] = "w00007",
        sensor_turb_code[] = "w01012", sensor_fengx_code[] = "a01008", sensor_fengs_code[] = "a01007",
        sensor_rain_code[] = "a01003", sensor_light_code[] = "a01004", sensor_temper2_code[] = "a01001",
        sensor_humid_code[] = "a01002", sensor_pressure_code[] = "a01006", sensor_noise_code[] = "LA";

    std::string hj_QN = get_current_timestamp();
    std::string accessdev_gps = gps_lat + gps_lon;

    // 使用 sprintf 构建数据段 (CP=&&...&&)
    sprintf((char*)data_segment,
        "QN=%s;ST=%s;CN=%s;PW=%s;MN=%s;Flag=%s;CP=&&Gps=%s;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf;%s-Rtd=%010.3lf&&",
        hj_QN.c_str(), m_st.c_str(), m_cn.c_str(), m_password.c_str(), m_mn_code.c_str(), m_flag.c_str(), accessdev_gps.c_str(),
        sensor_temper1_code, sensor_data[4], sensor_temper2_code, sensor_data[6], sensor_rongO_code, sensor_data[0],
        sensor_NH_code, sensor_data[1], sensor_Cu_code, sensor_data[2], sensor_Cd_code, sensor_data[3],
        sensor_lanlz_code, sensor_data[5], sensor_yels_code, sensor_data[7], sensor_diandl_code, sensor_data[8],
        sensor_Humid_1_code, sensor_data[9], sensor_tempAir_code, sensor_data[10], sensor_CO2_code, sensor_data[11],
        sensor_Light_1_code, sensor_data[12], sensor_NH3_code, sensor_data[13], sensor_depth_code, sensor_data[14],
        sensor_turb_code, sensor_data[15], sensor_TDS_code, sensor_data[16], sensor_fengx_code, sensor_data[17],
        sensor_fengs_code, sensor_data[18], sensor_rain_code, sensor_data[19], sensor_light_code, sensor_data[20],
        sensor_temper2_code, sensor_data[21], sensor_humid_code, sensor_data[22], sensor_pressure_code, sensor_data[23],
        sensor_noise_code, sensor_data[24]
    );

    // 计算长度和CRC
    int len_origin = strlen((char*)data_segment);
    std::string data_len = ensure_len_4(len_origin);
    unsigned int hjcrc_ship = crc16_checkout(data_segment, len_origin);

    // 返回最终的HJ212包
    return ensure_crc4_packet(hjcrc_ship, data_len, data_segment);
}


// 【修正】构建私有协议06包的实现
std::string ProtocolHandler::build_private_06_packet(const AppStateContext& context, const std::string& hj212_packet, const std::string& port_info) {
    char packet[2048] = { 0 };
    std::string cpu_mem = get_cpuOccupy();
    std::string accessdev_gps = context.gps_lat + context.gps_lon;

    int length = hj212_packet.length() + 54;
    std::string str_len = ensure_len_4(length);

    std::string communicateType = std::to_string(context.communicate_type_id);

    // 使用传入的 context 中的数据，而不是全局变量
    sprintf(packet, "$06%s%s%s00%s%s%s%s%s%s%s%s@",
        communicateType.c_str(), context.device_id.c_str(), context.net_id.c_str(),
        str_len.c_str(), context.isr_mac.c_str(), context.mac.c_str(), port_info.c_str(),
        accessdev_gps.c_str(), cpu_mem.c_str(),
        context.communicate_status.c_str(), hj212_packet.c_str());

    return std::string(packet);
}


// --- 以下是私有的辅助函数 ---

std::string ProtocolHandler::ensure_len_4(int param) {
    char buffer[5];
    sprintf(buffer, "%04d", param);
    return std::string(buffer);
}

std::string ProtocolHandler::ensure_crc4_packet(unsigned int param, const std::string& data_len, const unsigned char* data_segment) {
    char buffer[2048];
    sprintf(buffer, "##%s%s%04X\r\n", data_len.c_str(), data_segment, param);
    return std::string(buffer);
}

std::string ProtocolHandler::get_current_timestamp() {
    struct timeval tv;
    struct tm* p;
    char timestamp_now[100];
    char stringyear[5], stringmonth[3], stringday[3], stringhour[3], stringmin[3], stringsec[3], stringusec[4];

    gettimeofday(&tv, NULL);
    p = localtime(&tv.tv_sec);
    sprintf(stringyear, "%d", (p->tm_year + 1900));
    string_formater(p->tm_mon + 1, stringmonth);
    string_formater(p->tm_mday, stringday);
    string_formater(p->tm_hour, stringhour);
    string_formater(p->tm_min, stringmin);
    string_formater(p->tm_sec, stringsec);
    string_formater_usec(tv.tv_usec / 1000, stringusec);

    sprintf(timestamp_now, "%s%s%s%s%s%s%s", stringyear, stringmonth, stringday, stringhour, stringmin, stringsec, stringusec);
    return std::string(timestamp_now);
}

void ProtocolHandler::string_formater(int source, char* dest) {
    sprintf(dest, "%02d", source);
}

void ProtocolHandler::string_formater_usec(int source, char* dest) {
    sprintf(dest, "%03d", source);
}

unsigned int ProtocolHandler::crc16_checkout(const unsigned char* puchMsg, unsigned int usDataLen) {
    unsigned int i, j, crc_reg, check;
    crc_reg = 0xFFFF;
    for (i = 0; i < usDataLen; i++) {
        crc_reg = (crc_reg >> 8) ^ puchMsg[i];
        for (j = 0; j < 8; j++) {
            check = crc_reg & 0x0001;
            crc_reg >>= 1;
            if (check == 0x0001) {
                crc_reg ^= 0xA001;
            }
        }
    }
    return crc_reg;
}
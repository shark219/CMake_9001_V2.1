// 文件路径: include/utils/ProtocolHandler.h

#ifndef PROTOCOLHANDLER_H
#define PROTOCOLHANDLER_H

#include <string>
#include <vector>
#include <map>
#include <stdint.h>


// 【新增】定义一个结构体来传递所有需要的上下文状态
struct AppStateContext {
    std::string device_id;
    std::string net_id;
    std::string mac;
    std::string isr_mac;
    std::string gps_lat;
    std::string gps_lon;
    std::string communicate_status;
    int         communicate_type_id;
};

class ProtocolHandler {
public:
    // 构造函数，可以传入一些不常变化的配置
    ProtocolHandler(const std::string& mn_code, const std::string& password);
    ~ProtocolHandler();

    // 接收传感器数据，返回封装好的HJ212包
    std::string build_hj212_packet(const float sensor_data[], const std::string& gps_lat, const std::string& gps_lon);

    // 接收HJ212包，返回封装好的私有06包
    //std::string build_private_06_packet(const std::string& hj212_packet, const std::string& port_info);
    std::string build_private_06_packet(const AppStateContext& context, const std::string& hj212_packet, const std::string& port_info);  //修改】build_private_06_packet 的参数列表


    // 公开的通用工具
    std::string get_current_timestamp();


private:
    // 将原来的全局工具函数变为类的私有方法
    std::string ensure_len_4(int param);
    std::string ensure_crc4_packet(unsigned int param, const std::string& data_len, const unsigned char* data_segment);
    unsigned int crc16_checkout(const unsigned char* puchMsg, unsigned int usDataLen);
    void string_formater(int source, char* dest);
    void string_formater_usec(int source, char* dest);

    // 存储一些固定的协议字段
    std::string m_mn_code;
    std::string m_password;
    std::string m_st;
    std::string m_cn;
    std::string m_flag;
};

#endif // PROTOCOLHANDLER_H
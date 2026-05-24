// 文件路径: src/services/SensorManager.cpp

#include "services/SensorManager.h"
#include "services/softwarewdt.h" // <-- 【新增】为 CSoftwareWdt 提供完整定义
#include "app/Application.h"  
#include "utils/ProtocolHandler.h" 
#include <iostream>
#include <unistd.h>
#include <string.h> 
#include <math.h>   
#include <iomanip>
#include <errno.h>

// 引用外部定义的全局变量
extern std::string gps_lat, gps_lon;

// 构造函数
SensorManager::SensorManager(Application* app, CSoftwareWdt* watchdog, std::queue<std::string>* outgoing_queue, ProtocolHandler* protocol_handler)
    : m_watchdog(watchdog),
    m_p_outgoing_queue(outgoing_queue),
    m_protocol_handler(protocol_handler), // 初始化传入的协议处理器
    m_is_running(false),
    m_thread_id(0),
    m_modbus_ctx(nullptr),
    m_wdt_id(-1)
{
    pthread_mutex_init(&m_mutex, nullptr);
    pthread_cond_init(&m_cond, nullptr);
    m_slave_addresses = { 1,2,3,4,5,6,7,8,9,10,11,12,13 };
    if (!initialize_modbus()) {
        std::cerr << "SensorManager: Modbus initialization FAILED." << std::endl;
    }
}

// 析构函数
SensorManager::~SensorManager() {
    stop();
    if (m_modbus_ctx) {
        modbus_close(m_modbus_ctx);
        modbus_free(m_modbus_ctx);
    }
    pthread_mutex_destroy(&m_mutex);
    pthread_cond_destroy(&m_cond);
}

// 启动线程
void SensorManager::start() {
    if (m_is_running || !m_modbus_ctx) return;
    m_is_running = true;
    if (pthread_create(&m_thread_id, nullptr, &SensorManager::thread_entry, this) != 0) {
        perror("Failed to create SensorManager thread");
        m_is_running = false;
    }
}

// 停止线程
void SensorManager::stop() {
    if (!m_is_running) return;
    m_is_running = false;
    trigger_data_collection();
    if (m_thread_id != 0) {
        pthread_join(m_thread_id, nullptr);
        m_thread_id = 0;
    }
}

// 公开接口，用于唤醒线程
void SensorManager::trigger_data_collection() {
    pthread_mutex_lock(&m_mutex);
    pthread_cond_broadcast(&m_cond);
    pthread_mutex_unlock(&m_mutex);
}

// 静态线程入口
void* SensorManager::thread_entry(void* arg) {
    SensorManager* manager = static_cast<SensorManager*>(arg);
    manager->run_polling_loop();
    return nullptr;
}

// 初始化Modbus
bool SensorManager::initialize_modbus() {
    m_modbus_ctx = modbus_new_rtu("/dev/ttymxc2", 9600, 'N', 8, 1);
    if (!m_modbus_ctx) {
        fprintf(stderr, "Failed to create modbus context: %s\n", modbus_strerror(errno));
        return false;
    }
    modbus_rtu_set_serial_mode(m_modbus_ctx, MODBUS_RTU_RS485);
    modbus_rtu_set_rts(m_modbus_ctx, MODBUS_RTU_RTS_DOWN);
    modbus_set_debug(m_modbus_ctx, TRUE);

    if (modbus_connect(m_modbus_ctx) == -1) {
        fprintf(stderr, "Modbus connection failed: %s\n", modbus_strerror(errno));
        modbus_free(m_modbus_ctx);
        m_modbus_ctx = nullptr;
        return false;
    }
    else {
        std::cout << "SensorManager: Modbus connection successful!" << std::endl;
        return true;
    }
}

// 线程主循环 (原 get_ship_data 逻辑)
void SensorManager::run_polling_loop() {
    const char* threadname = "get_ship_data";
    const int softdogTimeout = 30;
    //m_wdt_id = m_watchdog->RequestSoftwareWdtID(threadname, softdogTimeout);
    // 【修改】注册时传入自己的线程ID
    m_wdt_id = m_watchdog->RequestSoftwareWdtID(threadname, pthread_self(), softdogTimeout);

    while (m_is_running) {
        pthread_mutex_lock(&m_mutex);
        pthread_cond_wait(&m_cond, &m_mutex);
        pthread_mutex_unlock(&m_mutex);

        if (!m_is_running) break;

        reset_sensor_values();

        uint16_t tab_reg[512] = { 0 };
        uint8_t a, b, c, d;
        int index_flag = 0;

        for (int slave_id : m_slave_addresses) {
            if (!m_is_running) break;

            std::cout << "开始获取数景艇传感器" << index_flag + 1 << "数据" << std::endl;
            modbus_set_slave(m_modbus_ctx, slave_id);
            memset(tab_reg, 0, sizeof(tab_reg));
            int regs = -1;

            switch (index_flag) {
            case 0: //从设备1 溶解氧传感器
                regs = modbus_read_registers(m_modbus_ctx, 1, 2, tab_reg);
                if (regs != -1) {
                    c = int16_t_getH(tab_reg[0]); d = int16_t_getL(tab_reg[0]);
                    a = int16_t_getH(tab_reg[1]); b = int16_t_getL(tab_reg[1]);
                    printf(" -> Raw Hex: %02x%02x%02x%02x\n", a, b, c, d);
                    m_sensor_data_array[0] = float2decimal(a, b, c, d);
                }
                break;
            case 1: //从设备2 氨氮传感器
                regs = modbus_read_registers(m_modbus_ctx, 1, 2, tab_reg);
                if (regs != -1) {
                    c = int16_t_getH(tab_reg[0]); d = int16_t_getL(tab_reg[0]);
                    a = int16_t_getH(tab_reg[1]); b = int16_t_getL(tab_reg[1]);
                    printf(" -> Raw Hex: %02x%02x%02x%02x\n", a, b, c, d);
                    m_sensor_data_array[1] = float2decimal(a, b, c, d);
                }
                break;
            case 2: //从设备3 铜离子传感器
                regs = modbus_read_registers(m_modbus_ctx, 1, 2, tab_reg);
                if (regs != -1) {
                    c = int16_t_getH(tab_reg[0]); d = int16_t_getL(tab_reg[0]);
                    a = int16_t_getH(tab_reg[1]); b = int16_t_getL(tab_reg[1]);
                    printf(" -> Raw Hex: %02x%02x%02x%02x\n", a, b, c, d);
                    m_sensor_data_array[2] = float2decimal(a, b, c, d) * 1000;
                }
                break;
            case 3: //从设备4 镉离子传感器
                regs = modbus_read_registers(m_modbus_ctx, 1, 2, tab_reg);
                if (regs != -1) {
                    c = int16_t_getH(tab_reg[0]); d = int16_t_getL(tab_reg[0]);
                    a = int16_t_getH(tab_reg[1]); b = int16_t_getL(tab_reg[1]);
                    printf(" -> Raw Hex: %02x%02x%02x%02x\n", a, b, c, d);
                    m_sensor_data_array[3] = float2decimal(a, b, c, d);
                }
                break;
            case 4: //从设备5 蓝绿藻传感器
                regs = modbus_read_registers(m_modbus_ctx, 9728, 4, tab_reg);
                if (regs != -1) {
                    d = int16_t_getH(tab_reg[0]); c = int16_t_getL(tab_reg[0]);
                    b = int16_t_getH(tab_reg[1]); a = int16_t_getL(tab_reg[1]);
                    printf(" -> Raw Hex (Temp): %02x%02x%02x%02x\n", a, b, c, d);
                    m_sensor_data_array[4] = float2decimal(a, b, c, d);
                    d = int16_t_getH(tab_reg[2]); c = int16_t_getL(tab_reg[2]);
                    b = int16_t_getH(tab_reg[3]); a = int16_t_getL(tab_reg[3]);
                    printf(" -> Raw Hex (藻): %02x%02x%02x%02x\n", a, b, c, d);
                    m_sensor_data_array[5] = float2decimal(a, b, c, d) * 0.0001;
                }
                break;
            case 5: //从设备6 叶绿素传感器
                regs = modbus_read_registers(m_modbus_ctx, 9728, 4, tab_reg);
                if (regs != -1) {
                    d = int16_t_getH(tab_reg[0]); c = int16_t_getL(tab_reg[0]);
                    b = int16_t_getH(tab_reg[1]); a = int16_t_getL(tab_reg[1]);
                    printf(" -> Raw Hex (Temp): %02x%02x%02x%02x\n", a, b, c, d);
                    m_sensor_data_array[6] = float2decimal(a, b, c, d);
                    d = int16_t_getH(tab_reg[2]); c = int16_t_getL(tab_reg[2]);
                    b = int16_t_getH(tab_reg[3]); a = int16_t_getL(tab_reg[3]);
                    printf(" -> Raw Hex (叶): %02x%02x%02x%02x\n", a, b, c, d);
                    m_sensor_data_array[7] = float2decimal(a, b, c, d);
                }
                break;
            case 6: //从设备7 电导率传感器
                regs = modbus_read_registers(m_modbus_ctx, 0, 10, tab_reg);
                if (regs != -1) {
                    c = int16_t_getH(tab_reg[0]); d = int16_t_getL(tab_reg[0]);
                    a = int16_t_getH(tab_reg[1]); b = int16_t_getL(tab_reg[1]);
                    printf(" -> Raw Hex (电导率): %02x%02x%02x%02x\n", a, b, c, d);
                    m_sensor_data_array[8] = float2decimal(a, b, c, d) * 1000;
                    c = int16_t_getH(tab_reg[6]); d = int16_t_getL(tab_reg[6]);
                    a = int16_t_getH(tab_reg[7]); b = int16_t_getL(tab_reg[7]);
                    printf(" -> Raw Hex (TDS): %02x%02x%02x%02x\n", a, b, c, d);
                    m_sensor_data_array[16] = float2decimal(a, b, c, d);
                }
                break;
            case 7: //从设备8 CO2传感器 (五合一)
                regs = modbus_read_registers(m_modbus_ctx, 0, 5, tab_reg);
                if (regs != -1) {
                    m_sensor_data_array[9] = tab_reg[0] * 0.1;
                    m_sensor_data_array[10] = tab_reg[1] * 0.1;
                    m_sensor_data_array[11] = tab_reg[2];
                    a = int16_t_getH(tab_reg[3]); b = int16_t_getL(tab_reg[3]);
                    c = int16_t_getH(tab_reg[4]); d = int16_t_getL(tab_reg[4]);
                    printf(" -> Raw Hex (光照): %02x%02x%02x%02x\n", a, b, c, d);
                    m_sensor_data_array[12] = float2decimal(a, b, c, d);
                }
                break;
            case 8: //从设备9 NH3传感器
                regs = modbus_read_registers(m_modbus_ctx, 0, 1, tab_reg);
                if (regs != -1) {
                    printf(" -> Raw Hex: %04x\n", tab_reg[0]);
                    m_sensor_data_array[13] = tab_reg[0];
                }
                break;
            case 9: //从设备10 超声波测深仪
                regs = modbus_read_input_registers(m_modbus_ctx, 0, 2, tab_reg);
                if (regs != -1) {
                    a = int16_t_getH(tab_reg[0]); b = int16_t_getL(tab_reg[0]);
                    c = int16_t_getH(tab_reg[1]); d = int16_t_getL(tab_reg[1]);
                    printf(" -> Raw Hex: %02x%02x%02x%02x\n", a, b, c, d);
                    m_sensor_data_array[14] = float2decimal(a, b, c, d);
                }
                break;
            case 10: //从设备11 在线浊度传感器
                regs = modbus_read_registers(m_modbus_ctx, 0, 6, tab_reg);
                if (regs != -1) {
                    printf(" -> Raw Hex: %04x\n", tab_reg[0]);
                    m_sensor_data_array[15] = tab_reg[0] * 0.1;
                }
                break;
            case 11: //从设备12 气象仪
                regs = modbus_read_registers(m_modbus_ctx, 0, 7, tab_reg);
                if (regs != -1) {
                    m_sensor_data_array[17] = tab_reg[0];
                    m_sensor_data_array[18] = tab_reg[1] * 0.1;
                    m_sensor_data_array[19] = tab_reg[2];
                    m_sensor_data_array[20] = tab_reg[3] * 0.1;
                    m_sensor_data_array[21] = tab_reg[4] * 0.1;
                    m_sensor_data_array[22] = tab_reg[5] * 0.1;
                    m_sensor_data_array[23] = tab_reg[6] * 0.1;
                }
                break;
            case 12: //从设备13 噪声
                regs = modbus_read_registers(m_modbus_ctx, 0, 1, tab_reg);
                if (regs != -1) {
                    printf(" -> Raw Hex: %04x\n", tab_reg[0]);
                    m_sensor_data_array[24] = tab_reg[0] * 0.1;
                }
                break;
            } // end switch

            if (regs == -1) {
                fprintf(stderr, "读取数景艇传感器 %d 数据失败: %s\n", index_flag + 1, modbus_strerror(errno));
                sleep(4);
            }
            else {
                sleep(1);
            }
            index_flag++;
        } // end for loop

        package_and_queue_data();

        m_watchdog->KeepSoftwareWdtAlive(m_wdt_id);
        printf("thread of sensor in ship feed dog success\n");
    }

    m_watchdog->ReleaseSoftwareWdtID(m_wdt_id); // 【修改】使用ID释放
    std::cout << "SensorManager thread finished." << std::endl;
}

void SensorManager::package_and_queue_data() {
    // 1. 从主应用获取当前状态
    AppStateContext context = m_app->get_current_state();

    // 2. 调用协议处理器来构建HJ212包
    std::string hj212_packet = m_protocol_handler->build_hj212_packet(m_sensor_data_array, context.gps_lat, context.gps_lon);

    // 3. 调用协议处理器来构建私有06包，并传入上下文
    std::string waterData06 = m_protocol_handler->build_private_06_packet(context, hj212_packet, "100");

    // 4. 将最终数据包推入共享队列
    m_p_outgoing_queue->push(waterData06);
}

// 重置传感器数据数组
void SensorManager::reset_sensor_values() {
    for (int i = 0; i < 30; ++i) {
        m_sensor_data_array[i] = -999.0f;
    }
}

// --- 私有辅助方法 ---

float SensorManager::float2decimal(long int byte0, long int byte1, long int byte2, long int byte3) {
    long int realbyte0, realbyte1, realbyte2, realbyte3;
    char S;
    long int E, M;
    float D;
    realbyte0 = byte0; realbyte1 = byte1; realbyte2 = byte2; realbyte3 = byte3;
    if ((realbyte0 & 0x80) == 0) { S = 0; }
    else { S = 1; }
    E = ((realbyte0 << 1) | (realbyte1 & 0x80) >> 7) - 127;
    M = ((realbyte1 & 0x7f) << 16) | (realbyte2 << 8) | realbyte3;
    D = pow(-1, S) * (1.0 + M / pow(2, 23)) * pow(2, E);
    return D;
}

uint8_t SensorManager::int16_t_getH(uint16_t a) {
    return (a >> 8) & 0xFF;
}

uint8_t SensorManager::int16_t_getL(uint16_t a) {
    return a & 0xFF;
}
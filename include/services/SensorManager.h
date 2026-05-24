#ifndef SENSORMANAGER_H
#define SENSORMANAGER_H

#include <pthread.h>
#include <string>
#include <vector>
#include <queue>
#include <stdint.h>
#include <modbus/modbus.h>

// 前向声明，避免在头文件中循环包含，提高编译效率
class CSoftwareWdt;
class ProtocolHandler;
class Application; // 增加对Application的前向声明

class SensorManager {
public:
    // 构造函数：传入所有依赖项
    //SensorManager(CSoftwareWdt* watchdog, std::queue<std::string>* outgoing_queue, ProtocolHandler* protocol_handler);
    // 【修正】构造函数接收 Application 指针
    SensorManager(Application* app, CSoftwareWdt* watchdog, std::queue<std::string>* outgoing_queue, ProtocolHandler* protocol_handler);

    // 析构函数：负责清理资源
    ~SensorManager();

    // 公开接口，用于启动和停止数据采集线程
    void start();
    void stop();

    // 公开接口，供其他线程（如通信线程）调用，以唤醒本线程进行一次数据采集
    void trigger_data_collection();

private:
    Application* m_app; // 【新增】持有主应用对象的指针

    // 线程入口函数必须是静态的，这是pthread_create的要求
    static void* thread_entry(void* arg);
    // 实际的线程主循环
    void run_polling_loop();

    // 内部辅助函数
    bool initialize_modbus();
    void reset_sensor_values();
    void package_and_queue_data();

    // 将原有的全局工具函数变为类的私有方法
    float float2decimal(long int byte0, long int byte1, long int byte2, long int byte3);
    uint8_t int16_t_getH(uint16_t a);
    uint8_t int16_t_getL(uint16_t a);

    // 线程管理
    pthread_t m_thread_id;
    bool m_is_running;

    // Modbus相关成员变量
    modbus_t* m_modbus_ctx;
    std::vector<int> m_slave_addresses;

    // 用于存储一次轮询采集到的所有传感器数据
    float m_sensor_data_array[30];

    // 线程同步
    pthread_mutex_t m_mutex;
    pthread_cond_t m_cond;

    // 依赖对象的指针
    CSoftwareWdt* m_watchdog;
    int m_wdt_id;
    std::queue<std::string>* m_p_outgoing_queue; // 指向外部的待发送消息队列
    ProtocolHandler* m_protocol_handler;     // 指向协议处理器
};

#endif // SENSORMANAGER_H
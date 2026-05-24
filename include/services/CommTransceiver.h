// 文件路径: include/services/CommTransceiver.h

#ifndef COMMTRANSCEIVER_H
#define COMMTRANSCEIVER_H

#include <pthread.h>
#include <string>
#include <queue>
#include <mutex>
#include <condition_variable>
#include "services/softwarewdt.h"
#include "services/communicaManage.h"

// 前向声明，避免在头文件中循环包含
class SensorManager;
class dataStore;

class CommTransceiver {
public:
    // 构造函数：传入所有依赖项
    //CommTransceiver(CSoftwareWdt* watchdog, communicaManage* comm_manager, SensorManager* sensor_manager);
    // 【修正】构造函数现在接收 dataStore 指针
    CommTransceiver(CSoftwareWdt* watchdog, communicaManage* comm_manager, SensorManager* sensor_manager, dataStore* data_store);
   


    // 析构函数：负责清理资源
    ~CommTransceiver();

    // 公开接口，用于启动和停止收发线程
    void start();
    void stop();

    // 公开接口，提供线程安全的方式让其他模块向待发送队列中添加消息
    void queue_message_to_send(const std::string& msg);

private:
    // 线程入口函数
    static void* thread_entry(void* arg);
    // 实际的线程主循环 (原 send_mess 逻辑)
    void run_transceiver_loop();

    // 内部辅助函数，处理接收到的数据
    void handle_received_data(const std::string& data);

    // 线程管理
    pthread_t m_thread_id;
    bool m_is_running;

    // 消息队列与同步工具
    std::queue<std::string> m_outgoing_queue;
    std::queue<std::string> m_offline_cache_queue; // 用于离线缓存
    std::mutex m_queue_mutex; // <-- 确认声明为 std::mutex 类型

    // 依赖对象的指针
    CSoftwareWdt* m_watchdog;
    int m_wdt_id;
    communicaManage* m_comm_manager;
    SensorManager* m_sensor_manager; // 用于唤醒传感器线程
    dataStore* m_data_store; // 【新增】用于文件操作
};

#endif // COMMTRANSCEIVER_H
// 文件路径: src/services/CommTransceiver.cpp

#include "services/CommTransceiver.h"
#include "services/SensorManager.h"
#include "utils/protocol_process.h" // 仍需 packet20
#include "utils/dataStore.h"       // 需要 dataStore 的完整定义
#include <iostream>
#include <unistd.h>
#include <string.h>
#include <sys/select.h>
#include <sys/time.h>

// 引用外部全局变量
extern std::string mac;

// 构造函数
CommTransceiver::CommTransceiver(CSoftwareWdt* watchdog, communicaManage* comm_manager, SensorManager* sensor_manager, dataStore* data_store)
    : m_watchdog(watchdog),
    m_comm_manager(comm_manager),
    m_sensor_manager(sensor_manager),
    m_data_store(data_store), // 初始化 data_store 成员
    m_is_running(false),
    m_thread_id(0),
    m_wdt_id(-1)
{
    //pthread_mutex_init(&m_queue_mutex, nullptr);
    // 【修正】通过 m_data_store 对象来读取文件
    if (m_data_store) {
        m_data_store->readFromFile(m_outgoing_queue);
    }
}

// 析构函数
CommTransceiver::~CommTransceiver() {
    stop();
    // 【修正】通过 m_data_store 对象来写入文件
    if (m_data_store && !m_outgoing_queue.empty()) {
        m_data_store->writeToFile(m_outgoing_queue);
    }
    //pthread_mutex_destroy(&m_queue_mutex);
}

// 启动线程
void CommTransceiver::start() {
    if (m_is_running) return;
    m_is_running = true;
    if (pthread_create(&m_thread_id, nullptr, &CommTransceiver::thread_entry, this) != 0) {
        perror("Failed to create CommTransceiver thread");
        m_is_running = false;
    }
}

// 停止线程
void CommTransceiver::stop() {
    if (!m_is_running) return;
    m_is_running = false;
    if (m_thread_id != 0) {
        pthread_cancel(m_thread_id); // 可以使用cancel来强制退出select阻塞
        pthread_join(m_thread_id, nullptr);
        m_thread_id = 0;
    }
}

// 线程安全的入队函数
void CommTransceiver::queue_message_to_send(const std::string& msg) {
    std::lock_guard<std::mutex> lock(m_queue_mutex);
    m_outgoing_queue.push(msg);
}

// 静态线程入口
void* CommTransceiver::thread_entry(void* arg) {
    CommTransceiver* transceiver = static_cast<CommTransceiver*>(arg);
    transceiver->run_transceiver_loop();
    return nullptr;
}

// 线程主循环 (原 send_mess 逻辑)
// 线程主循环 (逻辑不变)
void CommTransceiver::run_transceiver_loop() {
    std::cout << " start trans message to getway" << std::endl;

    const char* const threadname = "trans_message";
    const int softdogTimeout = 30;
    m_wdt_id = m_watchdog->RequestSoftwareWdtID(threadname, pthread_self(), softdogTimeout);
    uint8_t rx_buffer[256];

    while (m_is_running) {
        m_watchdog->KeepSoftwareWdtAlive(m_wdt_id);

        int deviceFd = m_comm_manager->getSuccessFd();
        if (deviceFd < 0) {
            sleep(1);
            continue;
        }

        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(deviceFd, &read_fds);

        struct timeval timeout;
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        int ret = select(deviceFd + 1, &read_fds, NULL, NULL, &timeout);

        if (ret > 0) {
            if (FD_ISSET(deviceFd, &read_fds)) {
                memset(rx_buffer, 0, sizeof(rx_buffer));
                int read_len = read(deviceFd, rx_buffer, sizeof(rx_buffer) - 1);

                if (read_len == 0) {
                    std::cout << "<<<<<<<<<<<<<ISR Quit<<<<<<<<<<<<<<" << std::endl;
                    m_comm_manager->reinit(m_comm_manager->getSuccessId(), 0);
                    continue;
                }
                else if (read_len > 0) {
                    std::string recv_message((char*)rx_buffer, read_len);
                    handle_received_data(recv_message);
                }
            }
        }
        else if (ret < 0) {
            perror("select error in CommTransceiver");
            sleep(1);
        }

        std::string msg_to_send;
        {
            std::lock_guard<std::mutex> lock(m_queue_mutex);
            if (!m_outgoing_queue.empty()) {
                msg_to_send = m_outgoing_queue.front();
                m_outgoing_queue.pop();
            }
        }

        if (!msg_to_send.empty()) {
            int write_len = write(deviceFd, msg_to_send.c_str(), msg_to_send.length());
            if (write_len < 0) {
                perror("write error in CommTransceiver");
            }
            else {
                std::cout << "Transmitted data packet: " << msg_to_send << std::endl;
            }
        }
    }

    m_watchdog->ReleaseSoftwareWdtID(m_wdt_id); // 【修改】使用ID释放
    std::cout << "CommTransceiver thread finished." << std::endl;
}

// 处理接收到的数据
void CommTransceiver::handle_received_data(const std::string& data) {
    std::cout << "Message From The Gateway：" << data << std::endl;
    if (data.length() < 3) return; // 增加安全检查

    std::string recv_protocol = data.substr(1, 2);

    if (recv_protocol == "03") { // REQ_DATA
        if (data.length() < 38) return;
        std::string recv_mac = data.substr(22, 16);
        if (recv_mac == mac) {  // 依赖全局变量 mac
            std::cout << "Received data request, waking up sensor thread..." << std::endl;
            if (m_sensor_manager) {
                m_sensor_manager->trigger_data_collection();
            }
        }
    }
    else if (recv_protocol == "20") { // TIME_SEND
        // packet20函数仍然是全局的，理想情况也应该被封装
        packet20(const_cast<std::string&>(data));
    }
}
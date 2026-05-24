// 文件路径: include/app/Application.h (最终完整版)

#ifndef APPLICATION_H
#define APPLICATION_H

#include <vector>
#include <string>
#include <queue>
#include <mutex>
#include <memory>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdint.h>

// 【修正】为 AppStateContext 提供定义，需要包含 ProtocolHandler.h
#include "utils/ProtocolHandler.h" 

// 向前声明所有依赖的类
class CSoftwareWdt;
class communicaManage;
class dataStore;
class SensorManager;
class CommTransceiver;
struct deviceRegist;

class Application {
public:
    Application();
    ~Application();

    // 程序的总入口函数
    int run();

    // 【修正】将 shutdown 和 s_instance 设为 public
    void shutdown();
    static Application* s_instance;

    // 【新增】提供获取应用状态的公共接口
    AppStateContext get_current_state() const;

private:
    // ---- 初始化与清理 ----
    void initialize_dependencies();
    void initialize_state();
    int  initialize_devices();
    void start_all_services();
    void read_config_files();
    void write_watch_file(int pid);
    void setup_signal_handler();
    static void signal_handler_entry(int signum);

    // ---- 线程入口与循环 ----
    static void* gps_thread_entry(void* arg);
    void run_gps_loop();
    static void* lan_server_thread_entry(void* arg);
    void run_lan_server_loop();
    static void* registration_thread_entry(void* arg);
    static void* watchdog_thread_entry(void* arg);

    // ---- 设备重连回调 ----
    static int lora_reinit_wrapper(int fd);
    static int wifi_reinit_wrapper(int fd);
    static int bt_reinit_wrapper(int fd);
    static int lan_reinit_wrapper(int fd);

    int lora_reinit_impl(int fd);
    int wifi_reinit_impl(int fd);
    int bt_reinit_impl(int fd);
    int lan_reinit_impl(int fd);

    // ---- 网络与工具函数 ----
    int connect_nonb(int sockfd, const struct sockaddr* saptr, socklen_t salen, int nsec);
    // get_mac 和 get_mn 的功能已被 read_config_files 取代，删除声明
    // std::string get_mn_code_from_file();
    // void get_mac_from_file();

    // ---- 核心模块对象 ----
    std::unique_ptr<CSoftwareWdt> m_watchdog;
    std::unique_ptr<communicaManage> m_comm_manager;
    std::unique_ptr<dataStore> m_data_store;
    std::unique_ptr<ProtocolHandler> m_protocol_handler;
    std::unique_ptr<SensorManager> m_sensor_manager;
    std::unique_ptr<CommTransceiver> m_comm_transceiver;

    // ---- 状态与线程管理 ----
    bool m_is_running; // 【新增】应用程序的全局运行状态标志
    int m_fd_lora, m_fd_wifi, m_fd_bt, m_fd_lan, m_fd_lan_server;
    std::string m_id, m_net_id, m_mac, m_bt_mac, m_isr_mac, m_mn_code;
    std::string m_cpu_occupy;
    std::string m_gps_lat, m_gps_lon;
    std::mutex m_gps_mutex;
    char m_communicate_status[5];
    std::queue<std::string> m_outgoing_queue;

    pthread_t m_tid_gps, m_tid_lan_server, m_tid_regist, m_tid_watchdog;

    struct sockaddr_in m_wifi_ser_addr;
    struct sockaddr_in m_lan_ser_addr;
    struct sockaddr_in m_Llan_ser_addr;
};

#endif // APPLICATION_H
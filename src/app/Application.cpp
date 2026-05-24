//###  * *重要说明 * *
//***代码填充** : 在上面的`Application.cpp`中，搭建了完整的框架，并迁移了大部分逻辑。需要将原来`main.cpp`中`dev_init`和`GET_GPS`等函数的** 具体实现细节** ，完整地复制粘贴到`Application`类对应的成员函数中，并将所有对全局变量的访问，都改为对** 类成员变量** （`m_...`）的访问。
//*** 过渡设计** : 为了让旧的C风格线程函数（如`device_regist`）能够继续工作，我暂时保留了几个关键的全局变量，并通过在`Application`构造函数中赋值的方式来同步它们。这是完成重构的必要妥协。
//*** 内存管理** : 新的代码大量使用了`std: : unique_ptr`，这是一种** 智能指针** 。当`app`对象在`main`函数结束时被销毁，它所拥有的所有模块对象都会被** 自动、安全地释放** ，彻底杜绝了内存泄漏的风险。
//
//完成以上修改后，您的项目就拥有了一个真正意义上的、现代化的C++应用架构。

#include "app/Application.h"

// 引入所有需要的模块头文件
#include "drivers/lora.h"
#include "drivers/bluetooth.h"
#include "drivers/usbctl.h"
#include "drivers/usart.h"
#include "utils/get.h"
#include "services/registManage.h"
#include "utils/protocol_process.h"

// =======================================================================
// --- 【新增部分】为所有依赖的类提供完整定义 ---
// =======================================================================
#include "services/SensorManager.h"
#include "services/CommTransceiver.h"
#include "utils/ProtocolHandler.h"
#include "utils/dataStore.h"
// =======================================================================

#include <iostream>
#include <unistd.h>
#include <signal.h>
#include <string.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <errno.h>


#define DEBUG                         // 是否打开调试模式
#define WIFI_SERVER_IP      "192.168.3.1"
#define WIFI_SERVER_PORT    1234
#define LAN_SERVER_IP       "192.168.2.1"
#define LAN_SERVER_PORT     2234
#define MODBUS_TTY          "/dev/ttymxc2"
#define BAUD_RATE           9600
#define SLAVE_ADDR          1
#define timeout             3
#define ZD_LAN_SERVER_IP    "192.168.31.101"
#define ZD_LAN_SERVER_PORT  3234
#define watchPathName       "/home/root/myWatch.txt"

// 全局变量的定义，用于兼容尚未迁移的C风格线程函数
// 这是过渡阶段的设计，最终目标是消除所有全局变量
std::string id, net_id, mac, bt_mac, Isr_mac, cpu_occupy, gps_lat, gps_lon, current_time;
char communicate_status[5];
communicaManage* CM;
int monitor_time = 4;
// 注意：这两个队列现在由CommTransceiver管理，理论上不应再是全局
// 但为了兼容registManage，暂时保留
std::queue<std::string> transMessage;
std::queue<std::string> readMessage;



// 初始化静态实例指针
Application* Application::s_instance = nullptr;

// 构造函数
Application::Application() {
    s_instance = this;

    m_is_running = false; // <-- 【新增】在构造时初始化为 false

    // 1. 在构造函数中，就完成配置读取，确保所有成员变量就绪
    read_config_files();

    // 2. 然后再用这些配置好的成员变量去初始化其他依赖模块
    initialize_dependencies();

    // 3. 最后初始化应用自身的状态
    initialize_state();
}

Application::~Application() {
    s_instance = nullptr;
}

// 初始化所有核心模块对象 (依赖注入) - 【修正版】
void Application::initialize_dependencies() {
    // 使用 new 和 unique_ptr 的构造函数来替代 std::make_unique
    m_watchdog = std::unique_ptr<CSoftwareWdt>(new CSoftwareWdt());
    m_comm_manager = std::unique_ptr<communicaManage>(new communicaManage());
    m_data_store = std::unique_ptr<dataStore>(new dataStore());

    // 【修正】不再调用已删除的函数，而是直接使用已在构造函数中被填充的成员变量 m_mn_code
    m_protocol_handler = std::unique_ptr<ProtocolHandler>(new ProtocolHandler(m_mn_code, "123456"));

    // 构造函数传入 this 指针
    m_sensor_manager = std::unique_ptr<SensorManager>(new SensorManager(this, m_watchdog.get(), &m_outgoing_queue, m_protocol_handler.get()));
    m_comm_transceiver = std::unique_ptr<CommTransceiver>(new CommTransceiver(m_watchdog.get(), m_comm_manager.get(), m_sensor_manager.get(), m_data_store.get()));

    // 将类成员指针赋值给旧的全局变量，以兼容旧的C风格线程函数
    CM = m_comm_manager.get();
}

// 初始化状态变量
void Application::initialize_state() {
    m_id = "FF";
    m_net_id = "0000";
    m_gps_lat = "NFFFF";
    m_gps_lon = "EFFFFF";
    memset(m_communicate_status, '0', sizeof(m_communicate_status) - 1);
    m_communicate_status[4] = '\0';

    // 将成员变量的值同步到全局变量，供旧函数使用
    id = m_id;
    net_id = m_net_id;
    gps_lat = m_gps_lat;
    gps_lon = m_gps_lon;
    strcpy(communicate_status, m_communicate_status);
}

// 应用程序主入口
int Application::run() {
    setup_signal_handler();

    write_watch_file(getpid());
    system("./power_12v.sh on");
    sleep(1);

    m_is_running = true; // <-- 【新增】在启动服务前，设置运行标志

    // 1. 在所有操作之前，首先读取配置
    // read_config_files() 已被移动到构造函数，此处不再需要调用

    // 2. 使用已读到的配置，进行依赖注入和对象创建
    initialize_dependencies();

    // 3. 将配置同步到旧的全局变量，以兼容尚未重构的模块
    mac = m_mac;
    id = m_id; // 同步其他状态
    net_id = m_net_id;
    gps_lat = m_gps_lat;
    gps_lon = m_gps_lon;
    strcpy(communicate_status, m_communicate_status);

    if (initialize_devices() == -1) {
        std::cerr << "FATAL: Device initialization failed. Shutting down." << std::endl;
        shutdown();
        return -1;
    }

    start_all_services();

    void* regist_result;
    pthread_join(m_tid_regist, &regist_result);

    if (reinterpret_cast<intptr_t>(regist_result) != 0) {
        std::cerr << "FATAL: Device registration failed. Shutting down." << std::endl;
        shutdown();
        return -1;
    }

    std::cout << "<<<<<<<<<<<<<<<<<<<<< Device Registration Successful >>>>>>>>>>>>>>>>>>>>>>>>" << std::endl;

    // 启动核心业务线程
    m_sensor_manager->start();
    m_comm_transceiver->start();

    // 等待程序被终止
    pthread_join(m_tid_watchdog, nullptr);
    std::cout << "Watchdog thread exited. Main loop is ending." << std::endl;

    shutdown();
    return 0;
}

void Application::start_all_services() {
    std::cout << "Starting all services..." << std::endl;

    pthread_create(&m_tid_gps, nullptr, &Application::gps_thread_entry, this);
    if (m_tid_gps != 0) {
        m_watchdog->RequestSoftwareWdtID("gps_thread", m_tid_gps, 30);
    }

    // 【修改】创建 regist_params 时，将 this 指针传入
    auto vec = m_comm_manager->getALLIfd();
    deviceRegist* regist_params = new deviceRegist(this, m_watchdog.get(), &vec);

    if (pthread_create(&m_tid_regist, nullptr, registration_thread_entry, regist_params) == 0) {
        m_watchdog->RequestSoftwareWdtID("registration_thread", m_tid_regist, 60);
    }

    pthread_create(&m_tid_watchdog, nullptr, watchdog_thread_entry, m_watchdog.get());
}



// 清理和关闭程序
void Application::shutdown() {
    std::cout << "Shutting down application..." << std::endl;

    m_is_running = false; // <-- 【新增】通知所有线程循环退出

    //m_sensor_manager->stop();
    //m_comm_transceiver->stop();
    // 1. 优雅地停止我们自己创建的类
    if (m_sensor_manager) m_sensor_manager->stop();
    if (m_comm_transceiver) m_comm_transceiver->stop();


    pthread_cancel(m_tid_gps);
    pthread_cancel(m_tid_watchdog);
    pthread_join(m_tid_gps, nullptr);

    system("echo 0 > /sys/class/leds/red/brightness");
    system("echo 0 > /sys/class/leds/yellow/brightness");
    system("echo 0 > /sys/class/leds/green/brightness");
    system("/home/root/power_12v.sh off");
    system("hwclock -w");
    system("killall wpa_supplicant");
    system("killall udhcpc");

    write_watch_file(0);

    std::cout << "Application shut down complete." << std::endl;
}

// 静态信号处理函数
void Application::signal_handler_entry(int signum) {
    if (s_instance) {
        s_instance->shutdown();
    }
    exit(signum);
}

void Application::setup_signal_handler() {
    signal(SIGINT, Application::signal_handler_entry);
    signal(SIGTERM, Application::signal_handler_entry);
}

void Application::write_watch_file(int pid) {
    const char* ptbuffer = std::to_string(pid).c_str();
    int fdWatch = open("/home/root/myWatch.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fdWatch > 0) {
        write(fdWatch, ptbuffer, strlen(ptbuffer));
        close(fdWatch);
    }
    else {
        perror("Failed to open watch file");
    }
}

void Application::read_config_files() {
    std::cout << "Reading configuration files..." << std::endl;

    // --- 1. 读取 MAC 地址 (原 get_mac 逻辑) ---
    FILE* fp_mac = fopen("./mac.txt", "r");
    if (fp_mac) {
        char buffer[100];
        if (fscanf(fp_mac, "%99s", buffer) == 1) { // 使用 %99s 防止缓冲区溢出
            m_mac = buffer;
            mac = m_mac; // 同步到旧的全局变量，以兼容
            std::cout << "  - MAC Address loaded: " << m_mac << std::endl;
        }
        fclose(fp_mac);
    } else {
        std::cerr << "  - ERROR: Failed to open ./mac.txt" << std::endl;
    }

    // --- 2. 读取 MN 标识 (原 get_MN 逻辑) ---
    FILE* fptr_mn = fopen("./hj_mn.txt", "r");
    if (fptr_mn) {
        char buffer[100];
        if (fscanf(fptr_mn, "%99[^\n]", buffer) == 1) { // 读取一整行
            m_mn_code = buffer;
            std::cout << "  - MN Code loaded: " << m_mn_code << std::endl;
        }
        fclose(fptr_mn);
    } else {
        std::cerr << "  - ERROR: Failed to open ./hj_mn.txt" << std::endl;
    }
}


// 硬件初始化 (原 dev_init 逻辑的完整实现)
int Application::initialize_devices() {
    std::cout << "--- Starting Device Initialization ---" << std::endl;
    std::vector<int> device_id_vec; // 用于跟踪成功初始化的设备fd

    //-----------------------------------------------------------
    // 1. 初始化 LoRa
    //-----------------------------------------------------------
    m_fd_lora = lora_open();
    if (m_fd_lora != -1) {
        device_id_vec.push_back(m_fd_lora);
        m_comm_manager->addCommunicateNode(LORA, m_fd_lora);
        m_comm_manager->callbackRgist(LORA, 0, &Application::lora_reinit_wrapper);
        std::cout << "Init success: lora. Device descriptor = " << m_fd_lora << std::endl;
        m_communicate_status[0] = '1';
        system("echo 1 > /sys/class/leds/red/brightness");
    }
    else {
        std::cout << "--> No lora device" << std::endl;
    }
    sleep(2);

    //-----------------------------------------------------------
    // 2. 初始化 Wi-Fi
    //-----------------------------------------------------------
    system("ifconfig wlan0 down");       // 先关闭无线网卡wlan0
    sleep(2);
    system("killall wpa_supplicant");    // 关闭所有wpa_supplicant进程
    sleep(1);
    system("killall udhcpc");             // 关闭所有udhcpc进程
    sleep(1);
    system("wpa_supplicant -i wlan0 -B -c /home/root/wifi.conf &"); // 后台连接wifi
    sleep(10);
    system("udhcpc -i wlan0 -t 8 -n");    // 获取ip地址
    sleep(5);

    int fd_wifi_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (fd_wifi_sock < 0) {
        std::cerr << "wifi: socket create failure" << std::endl;
    }
    else {
        std::cout << "wifi: socket create success, fd = " << fd_wifi_sock << std::endl;
        memset(&m_wifi_ser_addr, 0, sizeof(m_wifi_ser_addr));
        m_wifi_ser_addr.sin_family = AF_INET;
        m_wifi_ser_addr.sin_port = htons(WIFI_SERVER_PORT);
        m_wifi_ser_addr.sin_addr.s_addr = inet_addr(WIFI_SERVER_IP);

        if (connect_nonb(fd_wifi_sock, (struct sockaddr*)&m_wifi_ser_addr, sizeof(m_wifi_ser_addr), 3) < 0) {
            perror("wifi: connect failed");
            system("killall wpa_supplicant");
            system("killall udhcpc");
        }
        else {
            std::cout << "wifi: connect server success" << std::endl;
            m_fd_wifi = fd_wifi_sock;
            m_comm_manager->addCommunicateNode(WIFI, m_fd_wifi);
            m_comm_manager->callbackRgist(WIFI, 0, &Application::wifi_reinit_wrapper);
            device_id_vec.push_back(m_fd_wifi);
            m_communicate_status[1] = '1';
            system("echo 1 > /sys/class/leds/yellow/brightness");
        }
    }

    //--------------------------------------
    // 3. 初始化蓝牙
    //--------------------------------------
    m_fd_bt = bluetooth_open(m_bt_mac); // bluetooth_open 会填充 m_bt_mac
    if (m_fd_bt == -1) {
        m_bt_mac = ""; // 清空mac
        std::cout << "-> No blue_tooth device" << std::endl;
    }
    else {
        m_comm_manager->addCommunicateNode(BT, m_fd_bt);
        m_comm_manager->callbackRgist(BT, 0, &Application::bt_reinit_wrapper);
        device_id_vec.push_back(m_fd_bt);
        std::cout << "Init success: bluetooth. Device descriptor = " << m_fd_bt << std::endl;
        m_communicate_status[3] = '1';
        system("echo 1 > /sys/class/leds/green/brightness");
    }
    sleep(2);

    //-----------------------------------------------
    // 4. 初始化网口1 (作为TCP服务器，接收南水所数据)
    //-----------------------------------------------
    system("ifconfig eth0 192.168.31.101 netmask 255.255.255.0");
    sleep(2);
    m_fd_lan_server = socket(AF_INET, SOCK_STREAM, 0);
    if (m_fd_lan_server < 0) {
        std::cerr << "lan_server: socket create error: " << strerror(errno) << std::endl;
    }
    else {
        memset(&m_Llan_ser_addr, 0, sizeof(m_Llan_ser_addr));
        m_Llan_ser_addr.sin_family = AF_INET;
        m_Llan_ser_addr.sin_addr.s_addr = inet_addr(ZD_LAN_SERVER_IP);
        m_Llan_ser_addr.sin_port = htons(ZD_LAN_SERVER_PORT);
        if (bind(m_fd_lan_server, (struct sockaddr*)&m_Llan_ser_addr, sizeof(m_Llan_ser_addr)) < 0) {
            perror("lan_server: bind failed");
        }
        else {
            listen(m_fd_lan_server, 5);
            std::cout << "Init success: Lan Server. Device descriptor = " << m_fd_lan_server << std::endl;
        }
    }

    //-----------------------------------------------
    // 5. 初始化网口2 (作为TCP客户端，连接主服务器)
    //-----------------------------------------------
    system("ifconfig eth1 192.168.2.235 netmask 255.255.255.0");
    sleep(2);
    m_fd_lan = socket(AF_INET, SOCK_STREAM, 0);
    if (m_fd_lan < 0) {
        std::cerr << "lan_client: socket create error: " << strerror(errno) << std::endl;
    }
    else {
        memset(&m_lan_ser_addr, 0, sizeof(m_lan_ser_addr));
        m_lan_ser_addr.sin_family = AF_INET;
        m_lan_ser_addr.sin_addr.s_addr = inet_addr(LAN_SERVER_IP);
        m_lan_ser_addr.sin_port = htons(LAN_SERVER_PORT);

        if (connect(m_fd_lan, (struct sockaddr*)&m_lan_ser_addr, sizeof(m_lan_ser_addr)) < 0) {
            perror("lan_client: connect failed");
        }
        else {
            std::cout << "lan_client: connect server success" << std::endl;
            std::cout << "Init success: Lan Client. Device descriptor = " << m_fd_lan << std::endl;
            m_comm_manager->addCommunicateNode(LAN, m_fd_lan);
            m_comm_manager->callbackRgist(LAN, 0, &Application::lan_reinit_wrapper);
            device_id_vec.push_back(m_fd_lan);
            m_communicate_status[2] = '1';
        }
    }

    //-----------------------------------------------
    // 最终检查
    //-----------------------------------------------
    if (device_id_vec.empty()) {
        return -1; // 如果没有任何一个设备初始化成功，则返回失败
    }
    return device_id_vec.size();
}

// --- 线程入口的静态包装器 ---
void* Application::gps_thread_entry(void* arg) { static_cast<Application*>(arg)->run_gps_loop(); return nullptr; }
void* Application::registration_thread_entry(void* arg) { return device_regist(arg); }
void* Application::watchdog_thread_entry(void* arg) { return softwarewd(arg); }


// 线程主循环 (最终修正版)
void Application::run_gps_loop() {
    std::cout << "GPS thread started." << std::endl;
    system("/home/root/gps_test.sh &");
    sleep(60);

    const char* dev_path = "/dev/ttymxc7";
    int fd = open(dev_path, O_RDWR | O_NOCTTY);
    if (fd == -1) {
        perror("Open GPS device error!");
        return;
    }

    std::cout << "Open GPS device success!" << std::endl;
    set_opt1(fd, 9600, 8, 'n', 1);

    char line_buffer[300];
    char in_char;
    int i = 0;
    bool is_reading_sentence = false;

    while (m_is_running) {
        // 1. 拼装NMEA语句
        i = 0;
        memset(line_buffer, 0, sizeof(line_buffer));
        while (read(fd, &in_char, 1) > 0) {
            if (in_char == '$') {
                i = 0;
                is_reading_sentence = true;
            }
            if (is_reading_sentence) {
                if (i < sizeof(line_buffer) - 1) {
                    line_buffer[i++] = in_char;
                }
                if (in_char == '\n') {
                    line_buffer[i] = '\0';
                    break;
                }
            }
        }
        if (!m_is_running) break;

        // 2. 解析NMEA语句 (完全还原原始逻辑)
        char temp_line[300];
        strcpy(temp_line, line_buffer);

        char* token = strtok(temp_line, ",");
        if (token != NULL && (strcmp(token, "$GNRMC") == 0 || strcmp(token, "$GPRMC") == 0)) {
            char* time_str = strtok(NULL, ",");
            char* status = strtok(NULL, ",");

            // 检查定位状态位，必须是'A' (Active)
            if (status != NULL && status[0] == 'A') {
                char* lat_str = strtok(NULL, ",");
                char* lat_ns = strtok(NULL, ",");
                char* lon_str = strtok(NULL, ",");
                char* lon_ew = strtok(NULL, ",");

                if (lat_str && lat_ns && lon_str && lon_ew) {
                    // 3. 格式化经纬度字符串 (完全还原原始逻辑)
                    std::string s_lon = "";
                    s_lon = s_lon + lon_ew[0] + lon_str[0] + lon_str[1] + lon_str[2] + lon_str[3] + lon_str[4] + lon_str[6] + lon_str[7] + lon_str[8] + lon_str[9] + lon_str[10];

                    std::string s_lat = "";
                    s_lat = s_lat + lat_ns[0] + lat_str[0] + lat_str[1] + lat_str[2] + lat_str[3] + lat_str[5] + lat_str[6] + lat_str[7] + lat_str[8] + lat_str[9];

                    // 4. 线程安全地更新成员变量
                    {
                        std::lock_guard<std::mutex> lock(m_gps_mutex);
                        m_gps_lat = s_lat;
                        m_gps_lon = s_lon;
                        std::cout << "GPS Updated: " << m_gps_lat << ", " << m_gps_lon << std::endl;
                    }
                }
            }
            else {
                std::cout << "GPS signal is void (V) or status is not A, skipping." << std::endl;
            }
        }
        sleep(2);
    }
    close(fd);
    std::cout << "GPS thread finished." << std::endl;
}


// =======================================================================
//                  --- 完整的重连回调函数实现 ) ---
// =======================================================================
// --- LORA ---
int Application::lora_reinit_wrapper(int fd) {
    if (s_instance) return s_instance->lora_reinit_impl(fd);
    return -1;
}

int Application::lora_reinit_impl(int fd) {
    close(fd);
    m_fd_lora = lora_open();
    if (m_fd_lora != -1) {
        m_communicate_status[0] = '1';
        std::cout << "lora重新初始化成功" << std::endl;
    }
    else {
        std::cout << "lora重新初始化失败" << std::endl;
    }
    return m_fd_lora;
}


// --- WIFI ---
int Application::wifi_reinit_wrapper(int fd) {
    if (s_instance) return s_instance->wifi_reinit_impl(fd);
    return -1;
}

int Application::wifi_reinit_impl(int fd) {
    close(fd);
    // 重启Wi-Fi硬件和网络服务的系统命令
    system("ifconfig wlan0 down");
    sleep(2);
    system("killall wpa_supplicant");
    sleep(1);
    system("killall udhcpc");
    sleep(1);
    system("wpa_supplicant -i wlan0 -B -c /home/root/wifi.conf &");
    sleep(10);
    system("udhcpc -i wlan0 -t 8 -n");

    int fd_wifi_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (fd_wifi_sock < 0) {
        perror("wifi_reinit: socket create failure");
        return -1;
    }

    memset(&m_wifi_ser_addr, 0, sizeof(m_wifi_ser_addr));
    m_wifi_ser_addr.sin_family = AF_INET;
    m_wifi_ser_addr.sin_port = htons(1234); // WIFI_SERVER_PORT
    m_wifi_ser_addr.sin_addr.s_addr = inet_addr("192.168.3.1"); // WIFI_SERVER_IP

    if (connect_nonb(fd_wifi_sock, (struct sockaddr*)&m_wifi_ser_addr, sizeof(m_wifi_ser_addr), 3) < 0) {
        perror("wifi_reinit: connect failed");
        close(fd_wifi_sock);
        return -1;
    }

    std::cout << "wifi重新初始化成功" << std::endl;
    m_fd_wifi = fd_wifi_sock;
    m_communicate_status[1] = '1';
    system("echo 1 > /sys/class/leds/yellow/brightness");
    return m_fd_wifi;
}


// --- BLUETOOTH ---
int Application::bt_reinit_wrapper(int fd) {
    if (s_instance) return s_instance->bt_reinit_impl(fd);
    return -1;
}

int Application::bt_reinit_impl(int fd) {
    close(fd);
    m_fd_bt = bluetooth_open(m_bt_mac); // bluetooth_open会填充m_bt_mac
    if (m_fd_bt == -1) {
        m_bt_mac = "";
        std::cout << "-> No blue_tooth device on reinit" << std::endl;
        return -1;
    }
    else {
        std::cout << "bluetooth重新初始化成功" << std::endl;
        m_communicate_status[3] = '1';
        system("echo 1 > /sys/class/leds/green/brightness");
        return m_fd_bt;
    }
}


// --- LAN (有线网) ---
int Application::lan_reinit_wrapper(int fd) {
    if (s_instance) return s_instance->lan_reinit_impl(fd);
    return -1;
}

int Application::lan_reinit_impl(int fd) {
    close(fd);
    system("ifconfig eth1 192.168.2.235 netmask 255.255.255.0");
    sleep(2);

    m_fd_lan = socket(AF_INET, SOCK_STREAM, 0);
    if (m_fd_lan < 0) {
        perror("lan_reinit: socket create error");
        return -1;
    }

    memset(&m_lan_ser_addr, 0, sizeof(m_lan_ser_addr));
    m_lan_ser_addr.sin_family = AF_INET;
    m_lan_ser_addr.sin_port = htons(2234); // LAN_SERVER_PORT
    m_lan_ser_addr.sin_addr.s_addr = inet_addr("192.168.2.1"); // LAN_SERVER_IP

    if (connect(m_fd_lan, (struct sockaddr*)&m_lan_ser_addr, sizeof(m_lan_ser_addr)) < 0) {
        perror("lan_reinit: connect failed");
        close(m_fd_lan);
        return -1;
    }

    std::cout << "lan重新初始化成功" << std::endl;
    m_communicate_status[2] = '1';
    // 注意：原始代码这里返回了 fdL_lan，这可能是一个bug，应该返回新创建的 fd_lan
    return m_fd_lan;
}



// =======================================================================
// ---         【新增】以下是为解决VCR001警告而补充的函数实现         ---
// =======================================================================

/**
* 设置connect连接超时函数 (原 connect_nonb)
* @param sockfd 套接字
* @param saptr  远端地址
* @param salen  地址长度
* @param nsec   超时秒数
* @return -1 失败, 0 成功
*/
int Application::connect_nonb(int sockfd, const struct sockaddr* saptr, socklen_t salen, int nsec)
{
    int flags, n, error;
    socklen_t len;
    fd_set rset, wset;
    struct timeval tval;

    // 设置 socket 为非阻塞
    flags = fcntl(sockfd, F_GETFL, 0);
    fcntl(sockfd, F_SETFL, flags | O_NONBLOCK);

    error = 0;
    // 发起非阻塞 connect
    if ((n = connect(sockfd, saptr, salen)) < 0) {
        if (errno != EINPROGRESS) {
            return -1;
        }
    }

    // 如果立即连接成功
    if (n == 0) {
        goto done;
    }

    FD_ZERO(&rset);
    FD_SET(sockfd, &rset);
    wset = rset;
    tval.tv_sec = nsec;
    tval.tv_usec = 0;

    // 在 select 上等待连接完成
    if ((n = select(sockfd + 1, &rset, &wset, NULL, nsec ? &tval : NULL)) == 0) {
        close(sockfd);
        errno = ETIMEDOUT;
        return -1;
    }

    if (FD_ISSET(sockfd, &rset) || FD_ISSET(sockfd, &wset)) {
        len = sizeof(error);
        if (getsockopt(sockfd, SOL_SOCKET, SO_ERROR, &error, &len) < 0) {
            return -1;
        }
    }
    else {
        fprintf(stderr, "select error: socket not set\n");
    }

done:
    // 恢复 socket 的阻塞状态
    fcntl(sockfd, F_SETFL, flags);
    if (error) {
        close(sockfd);
        errno = error;
        return -1;
    }
    return 0;
}


// --- LAN Server (南水所数据接收) 线程实现 ---

// 静态线程入口，作为跳板
void* Application::lan_server_thread_entry(void* arg) {
    static_cast<Application*>(arg)->run_lan_server_loop();
    return nullptr;
}

// 实际的线程主循环 (原 Get_L_data 逻辑)
void Application::run_lan_server_loop() {
    std::cout << "-------- LAN Server Thread: Waiting for terminal connection --------" << std::endl;

    char rj45_0Data[1500] = { 0 };
    fd_set allset, rset;
    int client_fds[FD_SETSIZE]; // 使用数组管理客户端连接
    int maxfd, maxi, connfd, sockfd;

    for (int i = 0; i < FD_SETSIZE; i++) {
        client_fds[i] = -1;
    }
    maxi = -1;

    FD_ZERO(&allset);
    FD_SET(m_fd_lan_server, &allset);
    maxfd = m_fd_lan_server;

    while (m_is_running) {
        rset = allset;
        int nready = select(maxfd + 1, &rset, NULL, NULL, NULL);

        if (nready < 0) {
            perror("lan_server: select error");
            continue;
        }

        // 检查是否有新的客户端连接
        if (FD_ISSET(m_fd_lan_server, &rset)) {
            struct sockaddr_in cli_addr;
            socklen_t cliaddr_len = sizeof(cli_addr);
            connfd = accept(m_fd_lan_server, (struct sockaddr*)&cli_addr, &cliaddr_len);

            std::cout << "-------- LAN Server: New client connected, fd = " << connfd << " --------" << std::endl;

            int i;
            for (i = 0; i < FD_SETSIZE; i++) {
                if (client_fds[i] < 0) {
                    client_fds[i] = connfd;
                    break;
                }
            }

            if (i == FD_SETSIZE) {
                std::cerr << "Too many clients" << std::endl;
                close(connfd);
            }

            FD_SET(connfd, &allset);
            if (connfd > maxfd) maxfd = connfd;
            if (i > maxi) maxi = i;

            if (--nready <= 0) continue;
        }

        // 检查现有客户端是否有数据
        for (int i = 0; i <= maxi; i++) {
            if ((sockfd = client_fds[i]) < 0) continue;

            if (FD_ISSET(sockfd, &rset)) {
                ssize_t n = read(sockfd, rj45_0Data, sizeof(rj45_0Data) - 1);

                if (n == 0) { // 客户端关闭连接
                    std::cout << "-------- LAN Server: Client (fd=" << sockfd << ") disconnected --------" << std::endl;
                    close(sockfd);
                    FD_CLR(sockfd, &allset);
                    client_fds[i] = -1;
                }
                else if (n > 0) {
                    rj45_0Data[n] = '\0';
                    std::cout << "-------- LAN Server: Received data from fd=" << sockfd << " --------" << std::endl;

                    // 1. 【新增】从Application自身获取当前的状态，填充上下文
                    AppStateContext context = this->get_current_state();

                    // 2. 将收到的原始数据安全地转为字符串
                    std::string data_str((char*)rj45_0Data, n);

                    // 3. 【修正】在调用时传入必需的 context 参数
                    std::string packet_to_send = m_protocol_handler->build_private_06_packet(context, data_str, "111"); // RJ45 = "111"

                    m_comm_transceiver->queue_message_to_send(packet_to_send);
                    std::cout << "  - Queued data for upstream transmit." << std::endl;

                    write(sockfd, rj45_0Data, n);
                    std::cout << "  - Echoed data back to client." << std::endl;
                }

                if (--nready <= 0) break;
            }
        }
    }
    close(m_fd_lan_server);
    std::cout << "LAN Server thread finished." << std::endl;
}


// 【新增】实现 get_current_state 方法
AppStateContext Application::get_current_state() const {
    AppStateContext ctx;
    ctx.device_id = m_id;
    ctx.net_id = m_net_id;
    ctx.mac = m_mac;
    ctx.isr_mac = m_isr_mac;
    ctx.gps_lat = m_gps_lat;
    ctx.gps_lon = m_gps_lon;
    ctx.communicate_status = m_communicate_status;
    if (m_comm_manager) {
        ctx.communicate_type_id = m_comm_manager->getSuccessId();
    }
    else {
        ctx.communicate_type_id = 0;
    }
    return ctx;
}


// =======================================================================
// --- 【新增】全局桥接函数，为旧模块提供stop功能 ---
// =======================================================================
void stop(int signum)
{
    // 这个全局函数通过静态实例指针，调用当前Application对象的shutdown方法
    if (Application::s_instance) {
        Application::s_instance->shutdown();
    } else {
        // 如果Application对象不存在，则执行最基本的清理
        std::cerr << "FATAL: stop() called but no Application instance exists. Performing basic cleanup." << std::endl;
        system("echo 0 > /sys/class/leds/red/brightness");
        system("echo 0 > /sys/class/leds/yellow/brightness");
        system("echo 0 > /sys/class/leds/green/brightness");
        system("/home/root/power_12v.sh off");
    }
    exit(signum);
}
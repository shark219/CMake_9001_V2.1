#include "services/registManage.h"
#include "app/Application.h"
#include "utils/protocol_constants.h"
#include "utils/get.h"

#include <iostream>
#include <unistd.h>
#include <string.h>
#include <sys/time.h>
#include <sys/select.h>
#include <errno.h>

// 全局变量的声明，用于兼容尚未改造的C风格函数
extern std::string id, net_id, mac, Isr_mac, cpu_occupy, gps_lat, gps_lon, current_time;
extern char communicate_status[];
extern int monitor_time;

void* device_regist(void* arg)
{
    std::cout << "device_regist start!!!" << std::endl;
    struct timeval tv1, tv2;
    uint8_t RX_buf[RX_SIZE];
    int ret;
    int select_num = 1;
    int regist_num = 1;
    fd_set fdset;

    struct deviceRegist* dev = (struct deviceRegist*)arg;
    Application* app = dev->app;
    CSoftwareWdt* g_CsoftwareWdt = dev->g_CsoftwareWdt;
    std::vector<std::vector<int>>* vec = dev->vec;
    int size = (*vec).size() - 1;

    const char* const threadname = "device_regist";
    const int softdogTimeout = 60;
    int wdt_id = g_CsoftwareWdt->RequestSoftwareWdtID(threadname, pthread_self(), softdogTimeout);

select_again:
    g_CsoftwareWdt->KeepSoftwareWdtAlive(wdt_id);
    if (regist_num == 5) {
        size--;
        regist_num = 1;
        std::cout << "下一个通信设备开始注册" << std::endl;
        sleep(5);
    }
    if (size < 0) {
        std::cout << "一轮已经注册完毕, 注册失败，程序退出" << std::endl;
        if (app) app->shutdown();
        return (void*)-1;
    }

    while (1) {
        FD_ZERO(&fdset);
        FD_SET((*vec)[size][1], &fdset);
        tv1.tv_sec = 15;
        tv1.tv_usec = 0;
        g_CsoftwareWdt->KeepSoftwareWdtAlive(wdt_id);
        ret = select((*vec)[size][1] + 1, &fdset, NULL, NULL, &tv1);
        if (ret >= 0) goto sendreg_entrance;
        else {
            perror("regist select error");
            return (void*)-1;
        }
    }

sendreg_entrance:
    sleep(monitor_time / 4);

    cpu_occupy = get_cpuOccupy();
    std::string regist_message = "$" + std::string(REQ_REGISTER) + std::to_string((*vec)[size][0]) + id + net_id + "00" + "0026" + mac + communicate_status + "010" + gps_lon + gps_lat + cpu_occupy + "@";

    ret = write((*vec)[size][1], regist_message.c_str(), regist_message.length());

    if (ret <= 0) {
        std::cerr << "device_regist: write error:" << strerror(errno) << std::endl;
        regist_num++;
        goto select_again;
    }

    std::cout << "Sent registration request: " << regist_message << std::endl;

    for (int i = 0; i < 5; ++i) {
        FD_ZERO(&fdset);
        FD_SET((*vec)[size][1], &fdset);
        tv2.tv_sec = monitor_time;
        tv2.tv_usec = 0;
        g_CsoftwareWdt->KeepSoftwareWdtAlive(wdt_id);
        ret = select((*vec)[size][1] + 1, &fdset, NULL, NULL, &tv2);

        if (ret > 0) {
            memset(RX_buf, 0, sizeof(RX_buf));
            ret = read((*vec)[size][1], RX_buf, RX_SIZE);
            if (ret <= 0) continue;

            std::string regist_recv_message((char*)RX_buf, ret);
            std::cout << "Registration recv: " << regist_recv_message << std::endl;

            std::string recv_protocol = regist_recv_message.substr(1, 2);
            if (recv_protocol == REQ_SEND_INFO && regist_recv_message.substr(16, 16) == mac) {
                Isr_mac = regist_recv_message.substr(32, 16);
                id = regist_recv_message.substr(48, 2);
                net_id = regist_recv_message.substr(50, 4);
                goto registration_success;
            }
        }
    }

    regist_num++;
    goto select_again;

registration_success:
    std::cout << "Registration handshake successful, sending confirmation..." << std::endl;
    std::string confirm_message = "$" + std::string(REQ_REG_CONFIRM) + std::to_string((*vec)[size][0]) + id + net_id + "00" + "0012" + mac + id + "@";
    write((*vec)[size][1], confirm_message.c_str(), confirm_message.length());

    std::cout << "Waiting for timestamp..." << std::endl;
    for (int listen_num = 8; listen_num > 0; --listen_num) {
        g_CsoftwareWdt->KeepSoftwareWdtAlive(wdt_id);
        FD_ZERO(&fdset);
        FD_SET((*vec)[size][1], &fdset);
        tv2.tv_sec = 5; // 使用带超时的select，避免永久阻塞
        tv2.tv_usec = 0;
        ret = select((*vec)[size][1] + 1, &fdset, NULL, NULL, &tv2);

        if (ret > 0) {
            memset(RX_buf, 0, sizeof(RX_buf));
            ret = read((*vec)[size][1], RX_buf, RX_SIZE);
            if (ret <= 0) continue;

            std::string time_recvmessage((char*)RX_buf, ret);
            std::string recv_protocol = time_recvmessage.substr(1, 2);
            std::string recv_mac = time_recvmessage.substr(16, 16);

            if (recv_protocol == TIME_SEND && recv_mac == mac) {
                // =======================================================
                // --- 【已补全】时间同步的 system() 调用逻辑 ---
                // =======================================================
                current_time = time_recvmessage.substr(32, 17);
                std::string year_time_info = current_time.substr(0, 4);
                std::string month_time_info = current_time.substr(4, 2);
                std::string day_time_info = current_time.substr(6, 2);
                std::string hour_time_info = current_time.substr(8, 2);
                std::string minute_time_info = current_time.substr(10, 2);
                std::string sec_time_info = current_time.substr(12, 2);

                char time_command[100] = "";
                sprintf(time_command, "date -s \"%s-%s-%s %s:%s:%s\"",
                    year_time_info.c_str(), month_time_info.c_str(), day_time_info.c_str(),
                    hour_time_info.c_str(), minute_time_info.c_str(), sec_time_info.c_str());

                std::cout << "Executing time sync command: " << time_command << std::endl;
                system(time_command);
                system("hwclock -w"); // 将系统时间写入硬件时钟
                std::cout << "Timestamp received and system time updated." << std::endl;
                // =======================================================

                CM->setEnable((*vec)[size][0]);
                std::cout << "SAP注册成功, 通信方式 " << (*vec)[size][0] << " 已使能" << std::endl;

                g_CsoftwareWdt->ReleaseSoftwareWdtID(wdt_id);
                return (void*)0; // 成功退出
            }
        }
    }

    std::cout << "未收到时间戳, 注册失败，程序退出" << std::endl;
    if (app) app->shutdown();
    return (void*)-1;
}

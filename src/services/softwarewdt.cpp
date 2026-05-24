#include "services/softwarewdt.h"
#include <iostream>
#include <string.h>
#include <unistd.h>
#include <signal.h>

CSoftwareWdt::CSoftwareWdt() {
    for (int i = 0; i < REQUEST_WDT_MAX_NUM; i++) {
        m_fReqWdtFlg[i] = false;
        m_wWdtCount[i] = 0;
        m_wWdtTimeout[i] = 0;
        m_wwdtName[i] = nullptr;
        m_wWdtThreadId[i] = 0;
    }
}

CSoftwareWdt::~CSoftwareWdt() {}

// 注册一个新的线程进行监控
int CSoftwareWdt::RequestSoftwareWdtID(const char* cThreadName, pthread_t threadId, int wTimeout) {
    for (int i = 0; i < REQUEST_WDT_MAX_NUM; i++) {
        if (m_fReqWdtFlg[i] == false) {
            m_fReqWdtFlg[i] = true;
            m_wWdtTimeout[i] = wTimeout;
            m_wWdtCount[i] = 0;
            m_wwdtName[i] = cThreadName;
            m_wWdtThreadId[i] = threadId; // 【新增】保存线程ID
            std::cout << "SoftwareWDT: Thread '" << cThreadName << "' registered with ID " << i << std::endl;
            return i;
        }
    }
    std::cerr << "SoftwareWdt ERROR: No available WDT ID for thread '" << cThreadName << "'" << std::endl;
    return -1; // 没有可用的看门狗ID
}

// 释放一个监控
bool CSoftwareWdt::ReleaseSoftwareWdtID(int wWdtId) {
    if (wWdtId >= 0 && wWdtId < REQUEST_WDT_MAX_NUM) {
        if (m_fReqWdtFlg[wWdtId]) {
            std::cout << "SoftwareWDT: Releasing thread '" << m_wwdtName[wWdtId] << "' (ID: " << wWdtId << ")" << std::endl;
            m_fReqWdtFlg[wWdtId] = false;
            return true;
        }
    }
    return false;
}

// 喂狗
bool CSoftwareWdt::KeepSoftwareWdtAlive(int wWdtId) {
    if (wWdtId >= 0 && wWdtId < REQUEST_WDT_MAX_NUM) {
        if (m_fReqWdtFlg[wWdtId] == true) {
            m_wWdtCount[wWdtId] = 0; // 重置计数器
            return true;
        }
    }
    return false;
}

// 监控所有已注册的线程
void CSoftwareWdt::MontiorWdtRunState() {
    for (int i = 0; i < REQUEST_WDT_MAX_NUM; i++) {
        if (m_fReqWdtFlg[i] == true) {
            m_wWdtCount[i]++;
            if (m_wWdtCount[i] >= m_wWdtTimeout[i]) {
                // 线程超时
                std::cerr << "SoftwareWDT ERROR: Thread '" << m_wwdtName[i] << "' (ID: " << i << ") timeout!" << std::endl;

                // 尝试用 pthread_kill 检查线程是否存在
                if (pthread_kill(m_wWdtThreadId[i], 0) != 0) {
                    std::cerr << "  - Thread does not exist anymore. System will reboot." << std::endl;
                }
                else {
                    std::cerr << "  - Thread is still running but not feeding the dog. System will reboot." << std::endl;
                }

                // 执行最终的保护措施，重启系统
                system("sync"); // 同步文件系统，确保日志写入
                system("reboot");
            }
        }
    }
}

// 看门狗线程的主循环函数
void* softwarewd(void* arg) {
    CSoftwareWdt* g_CsoftwareWdt = static_cast<CSoftwareWdt*>(arg);
    if (!g_CsoftwareWdt) {
        std::cerr << "Watchdog thread started with null argument!" << std::endl;
        return nullptr;
    }

    std::cout << "Software Watchdog thread started." << std::endl;
    while (1) {
        sleep(1); // 每秒检查一次
        g_CsoftwareWdt->MontiorWdtRunState();
    }
    return nullptr;
}


// 旧的2参数注册函数，内部调用新的3参数版本，但传入一个无效的线程ID (0)
int CSoftwareWdt::RequestSoftwareWdtID(const char* cThreadName, int wTimeout)
{
    // 注意：这个旧接口无法让看门狗监控线程的存活状态，只能监控是否超时
    return this->RequestSoftwareWdtID(cThreadName, (pthread_t)0, wTimeout);
}

// 旧的2参数释放函数，内部调用新的1参数版本
bool CSoftwareWdt::ReleaseSoftwareWdtID(const char* cThreadName, int wWdtId)
{
    (void)cThreadName; // 明确告诉编译器，我们故意不用这个参数
    return this->ReleaseSoftwareWdtID(wWdtId);
}


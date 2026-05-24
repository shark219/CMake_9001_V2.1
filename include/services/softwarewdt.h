#pragma once
#ifndef _SOFTWAREWDT_H_
#define _SOFTWAREWDT_H_

#include <pthread.h>
#include <string>

#define REQUEST_WDT_MAX_NUM 20

class CSoftwareWdt
{
private:
    pthread_t   m_wWdtThreadId[REQUEST_WDT_MAX_NUM];
    const char* m_wwdtName[REQUEST_WDT_MAX_NUM];
    int         m_wWdtTimeout[REQUEST_WDT_MAX_NUM];
    int         m_wWdtCount[REQUEST_WDT_MAX_NUM];
    bool        m_fReqWdtFlg[REQUEST_WDT_MAX_NUM];

public:
    CSoftwareWdt();
    ~CSoftwareWdt();

    // 新的、推荐使用的接口
    int RequestSoftwareWdtID(const char* cThreadName, pthread_t threadId, int wTimeout);

    // 【新增】为旧代码保留的兼容性接口，重载了同名函数
    int RequestSoftwareWdtID(const char* cThreadName, int wTimeout);

    bool ReleaseSoftwareWdtID(int wWdtId);

    // 【新增】为旧代码保留的兼容性接口，重载了同名函数
    bool ReleaseSoftwareWdtID(const char* cThreadName, int wWdtId);

    bool KeepSoftwareWdtAlive(int wWdtId);
    void MontiorWdtRunState();
};

void* softwarewd(void* arg);

#endif

#pragma once
#ifndef _USART_H_
#define _USART_H_

#include <string>   // 【新增】为 std::string 提供定义
#include <queue>    // 【新增】为 std::queue 提供定义
#include <pthread.h>
#include "utils/protocol_constants.h" // 【新增】为 RS485_A 等宏提供定义

// 向前声明，避免在头文件中包含完整的 softwarewdt.h
class CSoftwareWdt;

void* usart_monitor(void* parm);
void* RS485_Monitor(void* arg);

/*用于给RS485_Monitor线程函数传递参数所设置的结构体*/
struct monitor485
{
	// 【修改】明确使用 std 命名空间
	std::queue<std::string>* que;
	CSoftwareWdt* g_CsoftwareWdt;

	// 【修改】明确使用 std 命名空间
	monitor485(std::queue<std::string>* q, CSoftwareWdt* wdt) : que(q), g_CsoftwareWdt(wdt) {};
};

#endif

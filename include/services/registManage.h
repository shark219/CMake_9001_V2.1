// 文件路径: include/services/registManage.h (最终修正版)

#pragma once
#ifndef _REGISTMANAGE_H_
#define _REGISTMANAGE_H_

#include <vector>
#include <string>
#include "services/softwarewdt.h"
#include "services/communicaManage.h"
#include "utils/protocol_constants.h"
#include "utils/protocol_process.h"

// 使用 std 命名空间
using namespace std;

// 【修正】为所有被依赖的全局变量提供外部声明
extern string id, net_id, mac, Isr_mac, cpu_occupy, gps_lat, gps_lon, current_time;
extern char communicate_status[];
extern int monitor_time;
extern communicaManage* CM; // <-- 【新增】这行声明解决了编译错误

class Application;

/*
结构体参数：为注册线程函数传参
*/
struct deviceRegist
{
	Application* app;
	CSoftwareWdt* g_CsoftwareWdt;
	vector<vector<int>>* vec;

	deviceRegist(Application* main_app, CSoftwareWdt* wdt, vector<vector<int>>* v)
		: app(main_app), g_CsoftwareWdt(wdt), vec(v) {};
};

/*
函数功能：通信设备的注册
*/
void* device_regist(void* arg);

// 这是一个未使用的函数声明，建议删除以消除警告
// void* device_registCsmaCd(void *arg);

#endif
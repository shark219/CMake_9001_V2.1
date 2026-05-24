// 文件路径: include/utils/protocol_constants.h
#ifndef PROTOCOL_CONSTANTS_H
#define PROTOCOL_CONSTANTS_H

// =======================================================================
// 1. 私有通信协议指令ID
// =======================================================================
#define REQ_REGISTER            "01"  // 注册请求
#define REQ_REG_CONFIRM         "02"  // 注册确认
#define REQ_DATA                "03"  // 数据请求
#define REQ_TXD_CONFIRM         "04"  // 数据上传确认
#define REQ_PARAM_CONFIRM       "05"  // 传感器参数变更执行确认
#define REQ_PARAM_SEND          "06"  // 传感器参数变更命令下发
#define REQ_ID_CONFIRM          "07"  // 接入设备ID变更执行确认
#define REQ_ID_SEND             "08"  // 接入设备ID变更命令下发
#define REQ_MONI_RET_CONFIRM    "09"  // 监测终端重置执行确认
#define REQ_MONI_RET            "10"  // 监测终端重置命令下发
#define REQ_ACC_RET_CONFIRM     "11"  // 接入设备重启执行确认
#define REQ_ACC_RET             "12"  // 接入设备重启命令下发
#define REQ_KEY_CONFIRM         "13"  // 更新通信秘钥执行确认
#define REQ_KEY_SEND            "14"  // 更新通信秘钥命令下发
#define REQ_ASK_KEY             "15"  // 请求通信秘钥
#define REQ_SEND_KEY            "16"  // 下发通信秘钥
#define REQ_SEND_INFO           "17"  // 网关参数下发
#define REQ_ACC_CLOSE           "18"  // 接入设备退网
#define REQ_GATEWAY_CLOSE       "19"  // 网关设备退网
#define TIME_SEND               "20"  // 时间戳下发
#define REQ_ACC_HEART           "EF"  // 接入设备心跳包
#define REQ_GATE_HEART          "FF"  // 网关设备心跳包

// =======================================================================
// 2. 通信设备管理ID号
// =======================================================================
#define LORA                    1     // lora的ID号
#define WIFI                    2     // wifi的ID号
#define BT                      3     // 蓝牙的ID号
#define LAN                     4     // 有线连接的ID号

// =======================================================================
// 3. SAP (传感器接入点) 的端口号信息
// =======================================================================
#define RS485_A                 "100" 
#define RS485_B                 "010" 
#define RS485_C                 "001" 
#define RS232                   "101"
#define RJ45                    "111"

// =======================================================================
// 4. 协议与缓冲区尺寸常量 (Protocol & Buffer Size Constants)
// =======================================================================
#define RX_SIZE                 58    // 最大协议包字节数
#define MAX_DATA_SIZE           43    // 最大数据包字节数
#define ACCESS_NET_COUNT        5     // 请求入网次数

#endif // PROTOCOL_CONSTANTS_H







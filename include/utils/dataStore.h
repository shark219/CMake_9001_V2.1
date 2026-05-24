// 文件路径: include/utils/dataStore.h (修正版)

#ifndef DATASTORE_H
#define DATASTORE_H

#include <string>
#include <queue>

class dataStore {
public:
    // 构造函数，可以传入缓存文件的路径
    dataStore(const std::string& storage_path = "/home/root/storefile.txt");
    ~dataStore();

    // 从本地缓存文件读取所有未发送的消息到队列中
    // @param message_queue: 用于接收数据的消息队列
    // @return: 读取到的消息数量
    int readFromFile(std::queue<std::string>& message_queue);

    // 将队列中所有未发送的消息写入到本地缓存文件
    // @param message_queue: 包含待写入数据的消息队列
    // @return: 成功写入的消息数量
    int writeToFile(std::queue<std::string>& message_queue);

private:
    // 使用 std::string 来自动管理内存，避免泄漏
    std::string m_storage_path;
};

#endif // DATASTORE_H
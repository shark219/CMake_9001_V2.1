// 文件路径: src/utils/dataStore.cpp (修正版)

#include "utils/dataStore.h"
#include <fstream>
#include <iostream>

// 构造函数
dataStore::dataStore(const std::string& storage_path)
    : m_storage_path(storage_path)
{
    std::cout << "DataStore initialized. Cache file path: " << m_storage_path << std::endl;
}

// 析构函数
dataStore::~dataStore() {}

// 实现：从文件读取数据到队列
int dataStore::readFromFile(std::queue<std::string>& message_queue) {
    std::ifstream infile(m_storage_path);
    if (!infile.is_open()) {
        // 文件不存在是正常情况（首次运行），无需报错
        return 0;
    }

    std::string line;
    int count = 0;
    while (std::getline(infile, line)) {
        if (!line.empty()) {
            message_queue.push(line);
            count++;
        }
    }
    infile.close();

    // 读取后清空文件，防止重复发送
    std::ofstream outfile(m_storage_path, std::ofstream::trunc);
    outfile.close();

    std::cout << "DataStore: Loaded " << count << " offline messages from " << m_storage_path << std::endl;
    return count;
}

// 实现：将队列数据写入文件
int dataStore::writeToFile(std::queue<std::string>& message_queue) {
    // 使用追加模式(ios::app)打开文件
    std::ofstream outfile(m_storage_path, std::ios::app);
    if (!outfile.is_open()) {
        std::cerr << "DataStore ERROR: Could not open file for writing: " << m_storage_path << std::endl;
        return -1;
    }

    int count = 0;
    while (!message_queue.empty()) {
        outfile << message_queue.front() << std::endl;
        message_queue.pop();
        count++;
    }
    outfile.close();

    if (count > 0) {
        std::cout << "DataStore: Wrote " << count << " unsent messages to " << m_storage_path << std::endl;
    }
    return count;
}
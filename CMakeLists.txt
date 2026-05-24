# 文件名: CMakeLists.txt (v2.0 企业版)

# 1. 设置 CMake 最低版本和项目信息
cmake_minimum_required(VERSION 3.16)
project(SAP_Project LANGUAGES C CXX)

# 2. 设置 C++ 标准
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 3. 自动查找所有源文件 (递归查找所有子目录)
file(GLOB_RECURSE SOURCES "src/*.cpp")

# 4. 定义最终生成的可执行文件名
add_executable(modbus_9001 ${SOURCES})

# 5. 指定头文件搜索路径 (关键改动！)
#    我们把 include 和 external 目录加入搜索路径
#    这样在代码中就可以用 #include "drivers/lora.h" 的形式了
target_include_directories(modbus_9001 PUBLIC 
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/libmodbus/include"
)

# 6. 指定库文件搜索路径
target_link_directories(modbus_9001 PUBLIC 
    "${CMAKE_CURRENT_SOURCE_DIR}/external/libmodbus/lib"
)

# 7. 链接所需的库
target_link_libraries(modbus_9001 
    modbus
    pthread
    m
)

# 8. 添加编译选项
target_compile_options(modbus_9001 PRIVATE -Wall -Wextra)

# 9. 打印输出信息
message(STATUS "Project restructured successfully!")
message(STATUS "Compiler: ${CMAKE_CXX_COMPILER}")
#include "app/Application.h"
#include <iostream>
#include <memory>
#include "utils/protocol_constants.h"

int main(int argc, char* argv[]) {
    std::cout << "========================================" << std::endl;
    std::cout << "       Application Starting Up...       " << std::endl;
    std::cout << "========================================" << std::endl;

    // 使用智能指针来管理Application对象的生命周期
    // 
    // 
    // 确保资源被释放
    //auto app = std::make_unique<Application>();
    std::unique_ptr<Application> app(new Application());
    int exit_code = app->run();

    std::cout << "========================================" << std::endl;
    std::cout << "    Application Exited with code: " << exit_code << "    " << std::endl;
    std::cout << "========================================" << std::endl;

    return exit_code;
}
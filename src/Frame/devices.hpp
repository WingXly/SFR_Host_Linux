#pragma once
#include <cstdint>   // 提供 std::uint8_t 等定长整数类型
#include <cstdio>    // 提供 std::perror 和 std::fprintf，用于打印错误信息
#include <termios.h> // Linux 终端/串口配置的核心头文件（定义了 termios 结构体）
#include <iostream>


namespace Device
{
    class Serial
    {
        private:
            int                 fd = -1;
            termios             tty{}; // 定义一个 termios 结构体，并初始化为全 0
            const std::string   port;

        /* 禁止拷贝，允许移动 */
        public:
            Serial(const Serial&)               = delete;
            Serial& operator= (const Serial&)   = delete;
            Serial(Serial&&); // 移动时需要重写fd的转移逻辑
            Serial& operator= (Serial&&)        = delete;

        public:
            Serial(const char* port_);
            ~Serial() noexcept;

        public:
            void close();
            auto open() -> bool;
            auto read(uint8_t* buf, size_t size) -> ssize_t;
            auto alive() -> bool;
    };
}

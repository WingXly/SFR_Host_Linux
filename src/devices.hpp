#include <cstdint>   // 提供 std::uint8_t 等定长整数类型
#include <cstdio>    // 提供 std::perror 和 std::fprintf，用于打印错误信息
#include <termios.h> // Linux 终端/串口配置的核心头文件（定义了 termios 结构体）


namespace Device
{
    class Serial
    {
        private:
            int fd;
            termios tty{}; // 定义一个 termios 结构体，并初始化为全 0

        public:
            Serial(const char port[]);
            auto close() -> void;
            auto read(uint8_t* buf, size_t size) -> ssize_t;
    };
}

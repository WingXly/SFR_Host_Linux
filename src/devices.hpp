#include <cerrno>    // 用于获取系统调用的错误码（比如下面的 errno 和 EINTR）
#include <cstdint>   // 提供 std::uint8_t 等定长整数类型
#include <cstdio>    // 提供 std::perror 和 std::fprintf，用于打印错误信息
#include <fcntl.h>   // 提供 open 函数用到的标志位，如 O_RDONLY, O_NOCTTY
#include <termios.h> // Linux 终端/串口配置的核心头文件（定义了 termios 结构体）
#include <unistd.h>  // POSIX 系统调用头文件，提供 read, close 等函数


namespace Device
{
    class Serial
    {
        public:
            int fd;

        private:
            termios tty{}; // 定义一个 termios 结构体，并初始化为全 0

        public: Serial(const char port[]);

        public: auto close_() -> void;
        public: auto read_(std::uint8_t* buf, unsigned int size) -> ssize_t;
    };
}

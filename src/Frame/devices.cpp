#include "devices.hpp"
#include "Abc/data_source.hpp"
#include <fcntl.h>   // 提供 open 函数用到的标志位，如 O_RDONLY, O_NOCTTY
#include <stdexcept>
#include <unistd.h>  // POSIX 系统调用头文件，提供 read, close 等函数
#include <cerrno>    // 用于获取系统调用的错误码（比如下面的 errno 和 EINTR）

using namespace DataIO::Device;


Serial::Serial(const char* port_):
    port(static_cast<std::string>(port_)),
    tty{},
    fd_{::open(port.c_str(), O_RDONLY | O_NOCTTY)}
{
    if (*fd_ == -1) {
        const int errno_bak = errno;
        throw DataIO::Error("打开串口失败: ", errno_bak); // 如果打开失败，打印系统错误原因
    }
    this->setup();
}


Serial::~Serial() noexcept
{
    if (*fd_ != -1) {
        this->close();
    }
}


void Serial::close()
{
    fd_.reset();
}


void Serial::setup()
{
    // 获取当前串口的属性参数到 tty，如果出错就关闭 fd 并退出
    if (tcgetattr(*fd_, &tty) == -1) {
        const int errno_bak = errno;
        std::perror("tcgetattr");
        this->close();
        throw DataIO::Error("无法获取当前串口的属性参数到 tty: ", errno);
    }
    
    cfmakeraw(&tty);
    cfsetspeed(&tty, B9600);

    tty.c_cflag &= ~(CSIZE | PARENB | CSTOPB | CRTSCTS); 
    tty.c_cflag |= (CS8 | CLOCAL | CREAD);
    
    tty.c_iflag &= ~(IXON | IXOFF | IXANY);
    tty.c_cc[VMIN] = 1;
    tty.c_cc[VTIME] = 0;

    if (tcsetattr(*fd_, TCSANOW, &tty) == -1) {
        const int errno_bak = errno;
        std::perror("tcsetattr");
        this->close();
        throw DataIO::Error("配置USB串口失败: ", errno_bak);
    }
}


auto Serial::alive() -> bool
{
    return (*fd_ != -1) ? true : false;
}


size_t Serial::generate(std::span<char> container)
{
    ssize_t S = ::read(*fd_, container.data(), container.size());
    if (S == -1) {
        throw std::runtime_error("接收消息时发生错误");
    } else {
        return static_cast<size_t>(S);
    }
}

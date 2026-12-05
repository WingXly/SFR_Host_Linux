#include "devices.hpp"
#include <fcntl.h>   // 提供 open 函数用到的标志位，如 O_RDONLY, O_NOCTTY
#include <unistd.h>  // POSIX 系统调用头文件，提供 read, close 等函数
#include <cerrno>    // 用于获取系统调用的错误码（比如下面的 errno 和 EINTR）

using namespace Device;


Serial::Serial(const char* port_):
    port(static_cast<std::string>(port_))
{
    if (fd == -1) {
        this->open();
    }
}


Serial::~Serial() noexcept
{
    if (fd != -1) {
        this->close();
    }
}


Serial::Serial(Serial&& origin):
    fd(origin.fd),
    tty(origin.tty),
    port(origin.port)
{
    origin.fd = -1;
    
}


void Serial::close()
{
    if (fd != -1) {
        ::close(fd);
        fd = -1;
    }
}


auto Serial::open() -> bool
{
    if (fd != -1) return true;

    fd = ::open(port.c_str(), O_RDONLY | O_NOCTTY);
    if (fd == -1) {
        std::perror("打开串口失败"); // 如果打开失败，打印系统错误原因
        return false;
    }

    // 获取当前串口的属性参数到 tty，如果出错就关闭 fd 并退出
    if (tcgetattr(fd, &tty) == -1) {
        std::perror("tcgetattr");
        this->close();
        fd = -1;
        return false;
    }
    
    cfmakeraw(&tty); // 【关键】把串口设为 Raw 模式，原样接收二进制，包括帧尾 0x0D
    cfsetspeed(&tty, B9600); // 设置波特率为 9600 (B9600 是宏定义)

    /* 配置控制模式标志 (c_cflag) */

    tty.c_cflag &= ~(CSIZE | PARENB | CSTOPB | CRTSCTS); 
    // CSIZE  : 清除字长（为后面设置8位做准备）
    // PARENB : 关闭奇偶校验 (No Parity)
    // CSTOPB : 1个停止位 (而不是2个)
    // CRTSCTS: 关闭硬件流控 (RTS/CTS)
    // &= ~(...) 表示将这几个位清零

    /* 
     * CSIZE的作用是指定字长，它占用2位掩码：
     *
     *  宏定义 |   CS5    CS6    CS7    CS8    CSIZE
     *  真实值 |   00     01     10     11     11
     *  
     * 如果不清除CSIZE就指定字长，例如从CS8切换至CS5，
     * 就会失败，因为指定字长使用的是“按位或”，无法从1变成0
     */

    tty.c_cflag |= (CS8 | CLOCAL | CREAD);
    // CS8   : 指数据类型为 uint8_t （即：字长为8）
    // CLOCAL: 忽略调制解调器控制线（本地连接）
    // CREAD : 启用接收器（允许读取数据）
    // |= 表示将这几个位置 1

    /* 配置输入模式标志 (c_iflag) */

    // 关闭软件流控 (XON/XOFF)
    tty.c_iflag &= ~(IXON | IXOFF | IXANY);

    // 配置控制字符 (c_cc)
    tty.c_cc[VMIN] = 1;  // 【关键】至少读到 1 个字节，read 函数才返回
    tty.c_cc[VTIME] = 0; // 无超时限制（一直阻塞等待数据）

    // tcsetattr：让上面的配置立即生效 (TCSANOW)
    if (tcsetattr(fd, TCSANOW, &tty) == -1) {
        std::perror("tcsetattr");
        this->close();
        fd = -1;
        return false;
    }

    return (fd != -1) ? true : false;
}


auto Serial::read(uint8_t* buf, size_t size) -> ssize_t
{
    return ::read(fd, buf, size);
}


auto Serial::alive() -> bool
{
    return (fd != -1) ? true : false;
}

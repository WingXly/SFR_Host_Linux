#include "myTcp.hpp"
#include <asm-generic/socket.h>
#include <cstddef>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>


TCP2::Service::Service(in_addr_t INADDR, uint16_t port):
    server_fd_ {socket(AF_INET, SOCK_STREAM, 0)} // 1. 创建服务端 Socket 套接字
{
    if (*server_fd_ == -1) {
        const int errno_bak = errno;
        throw TCP2::Error("服务端Socket套接字创建失败", errno_bak);
    }

    // 2. 开启端口复用
    int opt = 1;
    setsockopt(
        *server_fd_,
        SOL_SOCKET, SO_REUSEADDR,
        &opt, sizeof(opt)
    );

    // 3. 设置监听地址
    sockaddr_in server_addr_ = {};
    server_addr_.sin_family         =   AF_INET;
    server_addr_.sin_port           =   ::htons(port);
    server_addr_.sin_addr.s_addr    =   INADDR;

    // 4. 开启监听属性
    int R = bind(
        *server_fd_, 
        reinterpret_cast<struct sockaddr*>(&server_addr_),
        sizeof(server_addr_));
    if (R == -1) {
        const int errno_bak = errno;
        this->close();
        throw TCP2::Error("开启监听属性失败", errno_bak);
    }
}


auto TCP2::Service::listen(int concurrency = 5) -> Conn
{
    // 5. 开始监听 (最大等待队列长度默认为5)
    if (::listen(*server_fd_, concurrency) == -1) {
        const int errno_bak = errno;
        this->close();
        throw TCP2::Error("服务器监听时发生错误", errno_bak);
    }

    // 6. 接受连接并返回一个用于通信的 Conn
    sockaddr_in client_addr = {};
    socklen_t client_len = sizeof(client_addr);

    int client_fd = accept(
        *server_fd_,
        reinterpret_cast<struct sockaddr*>(&client_addr),
        &client_len);
    if (client_fd == -1) {
        const int errno_bak = errno;
        this->close();
        throw TCP2::Error("与客户端握手失败或手动退出", errno_bak);
    }
    
    return Conn{client_fd};
}


void TCP2::Service::shutdown()
{
    server_fd_.shutdown();
}


void TCP2::Service::close()
{
    this->server_fd_.reset();
}




TCP2::Conn::Conn(fd_t client_fd):
    client_fd_{client_fd}
{ }


auto TCP2::Conn::send(const char* data, const size_t size) const -> std::size_t
{
    auto n = ::send(*client_fd_, data, size, MSG_NOSIGNAL);
    if (n < 0) {
        const int errno_bak = errno;
        throw TCP2::Error("对端关闭", errno_bak);
    }
    
    return static_cast<size_t>(n);
}


auto TCP2::Conn::send(std::vector<char>& data) const -> std::size_t
{
    return this->send(data.data(), data.size());
}


auto TCP2::Conn::recv(char* container, const size_t size) -> std::size_t
{
    if (size <= 0) {
        const int errno_bak = errno;
        throw TCP2::Error("用于接收数据的容器尺寸为0", errno_bak);
    }

    ssize_t n = ::recv(*client_fd_, container, size, 0);
    if (n < 0) {
        const int errno_bak = errno;
        throw TCP2::Error("接收数据时发生错误", errno_bak);
    }

    return n;
}


auto TCP2::Conn::recv(std::vector<char>& buf) -> std::size_t
{
    if (buf.empty()) {
        const int errno_bak = errno;
        throw TCP2::Error("用于接收数据的容器尺寸为0", errno_bak);
    }

    ssize_t n = ::recv(*client_fd_, buf.data(), buf.size() - 1, 0);
    if (n < 0) {
        const int errno_bak = errno;
        throw TCP2::Error("接收数据时发生错误", errno_bak);
    }

    buf.resize(static_cast<size_t>(n));
    return n;
}


void TCP2::Conn::shutdown()
{
    this->client_fd_.shutdown();
}


void TCP2::Conn::close()
{
    this->client_fd_.reset();
}
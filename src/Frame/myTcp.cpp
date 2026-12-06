#include "myTcp.hpp"
#include <asm-generic/socket.h>
#include <cstddef>
#include <memory>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>


TCP2::Service::~Service()
{
    if (server_fd_ != -1) ::close(server_fd_);
}


TCP2::Service::Service(const char* address, std::uint16_t port):
    server_fd_ {socket(AF_INET, SOCK_STREAM, 0)} // 1. 创建服务端 Socket 套接字
{
    if (server_fd_ == -1) {
        throw std::runtime_error("服务端Socket套接字创建失败");
        return;
    }

    // 2. 开启端口复用
    int opt = 1;
    setsockopt(
        server_fd_,
        SOL_SOCKET, SO_REUSEADDR,
        &opt, sizeof(opt)
    );

    // 3. 设置监听地址
    sockaddr_in server_addr_;
    server_addr_.sin_family         =   AF_INET;
    server_addr_.sin_port           =   ::htons(port);
    server_addr_.sin_addr.s_addr    =   INADDR_ANY;

    // 4. 开启监听属性
    int R = bind(
        server_fd_, 
        reinterpret_cast<struct sockaddr*>(&server_addr_),
        sizeof(server_addr_));
    if (R == -1) {
        throw std::runtime_error("开启监听属性失败");
        this->close();
        return;
    }
}


auto TCP2::Service::listen(int concurrency = 5) -> Conn
{
    // 5. 开始监听 (最大等待队列长度默认为5)
    if (::listen(server_fd_, concurrency) == -1) {
        throw std::runtime_error("服务器监听时发生错误");
        this->close();
        return { };
    }

    // 6. 接受连接并返回一个用于通信的 Conn
    sockaddr_in client_addr{};
    
    socklen_t client_len = sizeof(client_addr);
    int client_fd = accept(
        server_fd_,
        reinterpret_cast<struct sockaddr*>(&client_addr),
        &client_len);
    if (client_fd == -1) {
        throw std::runtime_error("与客户端握手失败");
        this->close();
        return { };
    }
    
    return Conn{client_fd, std::move(client_addr)};
}


void TCP2::Service::close()
{
    if (this->server_fd_ != -1) {
        ::close(server_fd_);
        server_fd_ = -1;
    }
}



TCP2::Conn::Conn()
{
    delete this; // 这是未定义行为，但是我没有想到更好的办法来处理这个异常
}


TCP2::Conn::Conn(fd_t client_fd, sockaddr_in&& client_addr):
    client_fd_{std::make_unique<fd_t>(client_fd)},
    client_addr{std::make_unique<sockaddr_in>(client_addr)}
{
    memset(read_buffer, 0, READ_BUFFER_SIZE);
}


auto TCP2::Conn::write(const char* data, const size_t size) const -> std::size_t
{
    return ::send(*client_fd_, data, size, 0);
}


auto TCP2::Conn::write(std::vector<char>& data) const -> std::size_t
{
    return this->write(data.data(), data.size());
}


auto TCP2::Conn::recv(char* container, const size_t size) -> std::size_t
{
    if (size <= 0) {
        throw std::runtime_error("用于接收数据的容器尺寸为0");
        return -1;
    }

    return ::recv(*client_fd_, container, size, 0);
}


auto TCP2::Conn::recv(std::vector<char>& buf) -> std::size_t
{
    size_t n = buf.size() - 1;
    if (n <= 0) {
        throw std::runtime_error("用于接收数据的容器尺寸为0");
        return -1;
    }

    return ::recv(*client_fd_, buf.data(), n, 0);
}


void TCP2::Conn::close()
{
    if (*client_fd_ == -1) return;
    ::close(*client_fd_);
    *client_fd_ = -1;
}
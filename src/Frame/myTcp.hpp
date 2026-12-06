#pragma once
#include <vector>
#include <memory>
#include <stdexcept>
// 核心 socket API (socket, bind, listen, accept, connect, send, recv)
#include <sys/socket.h>
// 包含 IP 地址结构体 (sockaddr_in, sockaddr_in6 等)
#include <netinet/in.h> 
#include <arpa/inet.h>  // 包含 IP 转换函数 (inet_pton, inet_ntop)
// 提供 close() 函数关闭文件描述符
#include <unistd.h>
// 提供 memset() 函数，用于清零结构体
#include <cstring> 
// 提供 errno 全局变量和 strerror()，用于错误处理
#include <cerrno>       
#include <cstdio>       // 用于 printf/strerror
// 可选：设置非阻塞 I/O 等
#include <fcntl.h>


namespace TCP2
{
    typedef int fd_t;

    class Service;
    class Conn;

    /* ---------- 异常类型 ---------- */

    class Error : std::runtime_error
    {
        public:
        explicit Error(const std::string& msg):
            std::runtime_error(msg)
        { }              

        Error(const std::string& msg, int code):
            std::runtime_error(msg),
            error_code_(code)
        { }
    
        int code() const { return error_code_; }
    
        private:
            int error_code_ = 0;
    };

    /* ---------- 服务器 ---------- */

    class Service
    {
        public:
            ~Service();
            Service(const char* address, std::uint16_t port);
        
        public:
            Service(const Service&)             = delete;
            Service& operator=(const Service&)  = delete;
            Service(Service&&)                  = delete;
            Service& operator=(Service&&)       = delete;
        
        public:
            auto listen(int concurrency) -> Conn;
            void close();

        private:
            fd_t        server_fd_;
    };

    /* ---------- 用于通信的连接 ---------- */

    class Conn
    {
        #define READ_BUFFER_SIZE 1024

        public:
            ~Conn() = default;
            Conn(); // 仅用于发生异常时临时构造一个 Conn
            Conn(fd_t client_fd, sockaddr_in&& client_addr); // 由 Service::listen() 产生的连接
        
        public:
            Conn(const Conn&)               = delete;
            Conn& operator=(const Conn&)    = delete;
            Conn(Conn&&)                    = default; // 保留移动构造
            Conn& operator=(Conn&&)         = delete;
        
        public:
            auto write(const char* data, const size_t size) const -> std::size_t;
            auto write(std::vector<char>& data) const -> std::size_t;
            auto recv(char* container, const size_t size) -> std::size_t;
            auto recv(std::vector<char>& buf) -> std::size_t;
            void close();

        private:
            std::unique_ptr<fd_t>           client_fd_;
            std::unique_ptr<sockaddr_in>    client_addr;
            char                            read_buffer[READ_BUFFER_SIZE];
    };
}

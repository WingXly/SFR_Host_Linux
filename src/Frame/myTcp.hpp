#pragma once
#include "Abc/data_source.hpp"

#include <vector>
#include <span>
#include <stdexcept>
#include <iostream>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstring>
#include <cerrno>
#include <cstdio> 
#include <fcntl.h>



namespace DataIO::TCP2
{
    typedef int fd_t;

    class Service;
    class Conn;

    /* ---------- 服务器 ---------- */

    class Service
    {
        public:
            ~Service() = default;
            Service(in_addr_t INADDR, uint16_t port);
        
        public:
            Service(const Service&)             = delete;
            Service& operator=(const Service&)  = delete;
            Service(Service&&)                  = delete;
            Service& operator=(Service&&)       = delete;
        
        public:
            auto listen(int concurrency) -> Conn;
            void shutdown();
            void close();

        private:
            DataIO::File server_fd_;
    };

    /* ---------- 用于通信的连接 ---------- */

    class Conn : public DataIO::ISource
    {
        private:
            static constexpr std::size_t READ_BUFFER_SIZE = 1024;

        public:
            ~Conn() = default;
            Conn(fd_t client_fd); // 由 Service::listen() 产生的连接

        public:
            Conn(const Conn&)               = delete;
            Conn& operator=(const Conn&)    = delete;
            Conn(Conn&&)                    = default; // 保留移动构造
            Conn& operator=(Conn&&)         = delete;

        public:
            auto send(const char* data, const size_t size) const -> size_t;
            auto send(std::vector<char>& data) const -> size_t;
            auto recv(char* container, const size_t size) -> size_t;

        public:
            bool alive() override;
            void shutdown();
            void close() override;
            size_t generate(char* container, const size_t size) override;

        private:
            DataIO::File client_fd_;
    };
}

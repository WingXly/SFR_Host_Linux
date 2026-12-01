#pragma once
#include <boost/asio.hpp>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>
#include <string>


namespace TCP
{
    namespace asio = boost::asio;
    using tcp = asio::ip::tcp;


    struct IOData_t {
        std::size_t size = 0;
        boost::system::error_code ec = {};
    };


    /* --------------- 基  类 --------------- */
    class Base
    {
        public:
            virtual ~Base() = default;
            Base(): socket_(io_) { }

        /* 禁止拷贝和移动 */
        public:
            Base(const Base&) = delete;
            Base& operator=(const Base&) = delete;
            Base(Base&&) = delete;
            Base& operator=(Base&&) = delete;
        
        /* 库函数封装 */
        public:
            bool close();
            virtual bool open();
            bool send(const std::vector<char>& data);
            auto read(std::string& buffer, std::size_t capacity) -> IOData_t;
    
        /* 成员变量 */
        protected:
            asio::io_context  io_;
            tcp::socket       socket_;
    };


    /* --------------- 服务端 --------------- */
    class Server : public Base
    {
        public:
            ~Server() = default;
            Server(const char* address, std::uint16_t port);

        public:
            bool open();

        private:
            tcp::acceptor acceptor_;
    };


    /* --------------- 客户端 --------------- */
    class Client : public Base
    {
        public:
            ~Client() = default;
            Client(const char* address_, std::uint16_t port_);

        public:
            bool open();
        
        private:
            const std::string address_;
            std::uint16_t     port_;
    };
}
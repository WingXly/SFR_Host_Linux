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


    /* --------------- 服务端 --------------- */
    class Server
    {
        public:
            ~Server() = default;
            Server(const char* address, std::uint16_t port);

        /* 禁止拷贝和移动 */
        public:
            Server(const Server&) = delete;
            Server& operator=(const Server&) = delete;
            Server(Server&&) = delete;
            Server& operator=(Server&&) = delete;

        /* 库函数封装 */
        public:
            bool close();
            bool accept();
            bool send(const std::vector<char>& data);
            auto read(std::string& buffer, std::size_t capacity) -> IOData_t;

        /* 成员变量 */
        private:
            asio::io_context  io_;
            tcp::acceptor     acceptor_;
            tcp::socket       socket_;
    };


    /* --------------- 客户端 --------------- */
    class Client
    {
        public:
            ~Client() = default;
            Client(const char* address_, std::uint16_t port_);

        /* 禁止拷贝和移动 */
        public:
            Client(const Client&) = delete;
            Client& operator=(const Client&) = delete;
            Client(Client&&) = delete;
            Client& operator=(Client&&) = delete;
        
        /* 库函数封装*/
        public:
            bool connect();
            bool close();
            bool send(const std::vector<char>& data);
            auto read(std::string& buffer, std::size_t capacity) -> IOData_t;
        
        /* 成员变量 */
        private:
            asio::io_context  io_;
            tcp::socket       socket_;
            const std::string address_;
            std::uint16_t     port_;
    };
}
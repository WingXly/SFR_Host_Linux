#pragma once
#include <boost/asio.hpp>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <string>


namespace TCP
{
    /* --------------- 声  明 --------------- */


    namespace asio = boost::asio;
    using tcp = asio::ip::tcp;

    class SocketOperation;
    class Server;
    class Conn;
    class Client;


    /* --------------- 组  件 --------------- */


    class Operation
    {
        friend class Client;
        friend class Conn;

        public:
            ~Operation() = default;
            explicit Operation(tcp::socket&& socket_origin); // 工程实际中通常给单变量构造函数加上 explicit，防止在意想不到的地方发生主动构造
            explicit Operation(asio::io_context& io_origin);
        
        public:
            Operation(const Operation&)                 = delete;
            Operation& operator=(const Operation&)      = delete;
            Operation(Operation&&) noexcept             = default;
            Operation& operator=(Operation&&) noexcept  = default;
            
        /* 库函数封装 */
        public:
            bool close();                                               // 关闭连接。当socket最终处于关闭状态时返回true，否则返回false。
            auto send(const std::vector<char>& data) -> std::size_t;    // （阻塞式）发送一段消息。返回值的size表示已发送的字节数。
            auto send(const char* data, const size_t size) -> std::size_t;
            auto recv(std::vector<char>& buffer) -> std::size_t;        // （阻塞式）尽可能多的接收一段消息，但是不会超过参数所能承载的上限。
    
        /* 成员变量 */
        private:
            std::unique_ptr<tcp::socket> socket_;
    };


    /* --------------- 服务端 --------------- */


    class Server
    {
        public:
            ~Server() = default;
            Server(const char* address, std::uint16_t port);

        public:
            Server(const Server&)               = delete;
            Server& operator=(const Server&)    = delete;
            Server(Server&&)                    = delete;
            Server& operator=(Server&&)         = delete;

        public:
            auto listen() -> TCP::Conn;

        private:
            asio::io_context    io_;
            tcp::acceptor       acceptor_;
            tcp::socket         socket_;
    };


    class Conn
    {
        friend class Operation;

        public:
            Conn(const Conn&)                   = delete;
            Conn& operator=(const Conn&)        = delete;
            Conn(Conn&&) noexcept               = default;
            Conn& operator=(Conn&&) noexcept    = default;

        public:
            ~Conn() = default;
            explicit Conn(tcp::socket socket_origin);

        public:
            // 语法糖：conn->recv(...) 等价于 conn.op.recv(...)

            //  变量               类型
            //   p      :    std::unique_ptr<A>
            //  *P      :           A
            // &(*p)    :           A*
            auto operator->()       -> Operation*       { return &(*op_); }
            auto operator->() const -> const Operation* { return &(*op_); }
        
        private:
            std::unique_ptr<Operation> op_;
    };


    /* --------------- 客户端 --------------- */


    class Client
    {
        friend class Operation;

        public:
            Client(const Client&)               = delete;
            Client& operator=(const Client&)    = delete;
            Client(Client&&)                    = delete;
            Client& operator=(Client&&)         = delete;

        public:
            ~Client() = default;
            Client(const char* address, std::uint16_t port, asio::io_context& io);

        public:
            bool open(); // 关闭旧连接并重新连接。重新连接成功则返回true，否则返回false。

        public:
            // client->recv(...) 等价于 client.op.recv(...)
            auto operator->()       -> Operation*       { return &(*op_); }
            auto operator->() const -> const Operation* { return &(*op_); }
        
        private:
            asio::io_context&           io_;
            const std::string           address_;
            std::uint16_t               port_;
            std::unique_ptr<Operation>  op_;
    };
}

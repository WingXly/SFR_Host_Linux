#include "syncTcp.hpp"


/* ---------- 基类 ----------*/


TCP::Operation::Operation(tcp::socket socket_origin):
    socket_(std::move(socket_origin))
{ }


TCP::Operation::Operation(asio::io_context& io_origin):
    socket_(io_origin)
{ }


bool TCP::Operation::close()
{
    if (socket_.is_open()) {
        boost::system::error_code ec;
        socket_.shutdown(tcp::socket::shutdown_both, ec);
        socket_.close(ec);
        if (ec) {
            std::cerr << "socket关闭失败: " << ec.message() << std::endl;
            return false;
        }
    }
    return true;
}


auto TCP::Operation::send(const std::vector<char>& data) -> IOData_t
{
    IOData_t R = {};
    R.size = asio::write(socket_, asio::buffer(data), R.ec);
    if (R.ec) {
        std::cerr << "发送时中断：" << R.ec.message() << std::endl;
        std::cerr << "本次发送字节 " << R.size << " 个" << std::endl;
    }
    return R;
}


auto TCP::Operation::send(const char* data, const size_t size) -> IOData_t
{
    IOData_t R = {};
    R.size = asio::write(socket_, asio::buffer(data, size), R.ec);
    if (R.ec) {
        std::cerr << "发送时中断：" << R.ec.message() << std::endl;
        std::cerr << "本次发送字节 " << R.size << " 个" << std::endl;
    }
    return R;
}


auto TCP::Operation::recv(std::vector<char>& buffer) -> IOData_t
{
    IOData_t R = {};
    R.size = socket_.read_some(asio::buffer(buffer, buffer.size()), R.ec);
    return R;
}


/* ---------- 服务端 ----------*/


TCP::Server::Server(const char *address, std::uint16_t port):
    socket_(io_),
    acceptor_(io_, tcp::endpoint{asio::ip::make_address(address ? address : ""), port})
{
    boost::system::error_code ec;
    acceptor_.set_option(tcp::acceptor::reuse_address(true), ec); // 开启端口复用，防止重启时报错
}


auto TCP::Server::listen() -> TCP::Conn
{
    return TCP::Conn(acceptor_.accept());
}


/*
 * TCP::Conn 类的移动构造函数
 * 由于 Conn 的 socket_ 继承于 Base，所以在初始化 Conn 时要先初始化 Base
 * 在此我提供了Base的2个构造函数重载，其中一个是直接把原有的 socket_ 移动给新的 Base
 */
TCP::Conn::Conn(TCP::Conn&& origin):
    op_(std::move(origin.op_.socket_))
{ }


// 直接构造函数
TCP::Conn::Conn(tcp::socket socket_origin):
    op_(std::move(socket_origin))
{ }


/* ---------- 客户端 ----------*/


TCP::Client::Client(const char* address, std::uint16_t port):
    op_(io_),
    address_(address ? address : ""),
    port_(port)
{ }


bool TCP::Client::open()
{
    op_.close(); // 如果之前的 socket_ 还没关，先关掉它
    boost::system::error_code ec;
    op_.socket_.connect(
        tcp::endpoint(asio::ip::make_address(this->address_), this->port_),
        ec
    );
    if (ec) {
        std::cerr << "socket连接失败: " << ec.message() << std::endl;
        return false;
    }
    return true;
}
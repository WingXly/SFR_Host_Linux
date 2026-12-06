#include "syncTcp.hpp"
#include <iostream>


/* ---------- 组件 ----------*/


TCP::Operation::Operation(tcp::socket&& socket_origin):
    socket_{std::make_unique<tcp::socket>(std::move(socket_origin))}
{ }


TCP::Operation::Operation(asio::io_context& io_origin):
    socket_{std::make_unique<tcp::socket>(io_origin)}
{ }


bool TCP::Operation::close()
{
    if (!socket_) return true;
    
    if (socket_->is_open()) {
        boost::system::error_code ec;
        ec = socket_->shutdown(tcp::socket::shutdown_both, ec);
        ec = socket_->close(ec);
        if (ec) {
            std::cerr << "socket关闭失败: " << ec.message() << std::endl;
            return false;
        }
    }
    return true;
}


auto TCP::Operation::send(const std::vector<char>& data) -> std::size_t
{
    if (!socket_) return 0;
    return asio::write(*socket_, asio::buffer(data));
}


auto TCP::Operation::send(const char* data, const size_t size) -> std::size_t
{
    if (!socket_) return 0;
    return asio::write(*socket_, asio::buffer(data, size));
}


auto TCP::Operation::recv(std::vector<char>& buffer) -> std::size_t
{
    if (!socket_) return 0;
    return socket_->read_some(asio::buffer(buffer, buffer.size()));
}


/* ---------- 服务端 ----------*/


TCP::Server::Server(const char* address, std::uint16_t port):
    socket_(io_),
    acceptor_{io_, tcp::endpoint(asio::ip::make_address(address ? address : ""), port)}
{
    acceptor_.set_option(tcp::acceptor::reuse_address(true)); // 开启端口复用，防止重启时报错
}


auto TCP::Server::listen() -> TCP::Conn
{
    return TCP::Conn{acceptor_.accept()};
}


TCP::Conn::Conn(tcp::socket socket_origin):
    op_{std::make_unique<Operation>(std::move(socket_origin))}
{ }


/* ---------- 客户端 ----------*/


TCP::Client::Client(const char* address, std::uint16_t port, asio::io_context& io):
    op_{std::make_unique<Operation>(io_)},
    address_{address ? address : ""},
    port_{port},
    io_{io}
{ }


bool TCP::Client::open()
{
    op_->close(); // 如果之前的 socket_ 还没关，先关掉它
    boost::system::error_code ec;
    ec = op_->socket_->connect(
        tcp::endpoint(asio::ip::make_address(this->address_), this->port_),
        ec
    );
    if (ec) {
        std::cerr << "socket连接失败: " << ec.message() << std::endl;
        return false;
    }
    return true;
}

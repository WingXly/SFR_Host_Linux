#include "syncTcp.hpp"


TCP::Server::Server(const char *address, std::uint16_t port):
    acceptor_(io_, tcp::endpoint{asio::ip::make_address(address ? address : ""), port}),
    socket_(io_)
{
    boost::system::error_code ec;
    acceptor_.set_option(tcp::acceptor::reuse_address(true), ec); // 开启端口复用，防止重启时报错
}


bool TCP::Server::close()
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


bool TCP::Server::accept()
{
    this->close(); // 如果之前的 socket_ 还没关，先关掉它
    boost::system::error_code ec;
    acceptor_.accept(socket_, ec);
    if (ec) {
        std::cerr << "监听错误: " << ec.message() << std::endl;
        return false;
    }
    return true;
}


bool TCP::Server::send(const std::vector<char>& data)
{
    boost::system::error_code ec;
    asio::write(socket_, asio::buffer(data), ec);
    if (ec) {
        std::cerr << "发送失败：" << ec.message() << std::endl;
        return false;
    }
    return true;
}


auto TCP::Server::read(std::string& buffer, std::size_t capacity) -> IOData_t
{
    IOData_t R = {};
    R.size = socket_.read_some(asio::buffer(buffer, capacity), R.ec);
    return R;
}




TCP::Client::Client(const char* address, std::uint16_t port):
    address_(address ? address : ""),
    port_(port),
    socket_(io_)
{ }


bool TCP::Client::connect()
{
    if (socket_.is_open()) return true;
    boost::system::error_code ec;
    socket_.connect(
        tcp::endpoint(asio::ip::make_address(this->address_), this->port_),
        ec
    );
    if (ec) {
        std::cerr << "socket连接失败: " << ec.message() << std::endl;
        return false;
    }
    return true;
}


bool TCP::Client::close()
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


bool TCP::Client::send(const std::vector<char>& data)
{
    boost::system::error_code ec;
    asio::write(socket_, asio::buffer(data), ec);
    if (ec) {
        std::cerr << "socket发送失败: " << ec.message() << std::endl;
        return false;
    }
    return true;
}


auto TCP::Client::read(std::string& buffer, std::size_t capacity) -> IOData_t
{
    IOData_t R = {};
    R.size = socket_.read_some(asio::buffer(buffer, capacity), R.ec);
    return R;
}
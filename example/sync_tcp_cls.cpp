#include <boost/asio.hpp>
#include <cstddef>
#include <cstdint>

namespace asio = boost::asio;
using tcp = asio::ip::tcp;

class TcpServer
{
public:
    TcpServer(const char* address, std::uint16_t port)
        : io_{},
          acceptor_{
              io_,
              tcp::endpoint{asio::ip::make_address(address), port}
          },
          socket_{io_}
    {
    }

    ~TcpServer() = default;

    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;

    TcpServer(TcpServer&&) = delete;
    TcpServer& operator=(TcpServer&&) = delete;

    void accept()
    {
        acceptor_.accept(socket_);
    }

    std::size_t read(
        std::uint8_t* buffer,
        std::size_t capacity,
        boost::system::error_code& ec)
    {
        return socket_.read_some(asio::buffer(buffer, capacity), ec);
    }

    void write(const std::uint8_t* data, std::size_t size)
    {
        asio::write(socket_, asio::buffer(data, size));
    }

private:
    asio::io_context io_;
    tcp::acceptor acceptor_;
    tcp::socket socket_;
};
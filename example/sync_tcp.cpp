#include <boost/asio.hpp>
#include <array>
#include <cstdint>
#include <iostream>

namespace asio = boost::asio;
using tcp = asio::ip::tcp;

int main()
{
    try {
        asio::io_context io;

        // 创建监听器，绑定本机回环地址的 9000 端口并开始监听
        tcp::endpoint endpoint(asio::ip::make_address("127.0.0.1"), 9000);
        tcp::acceptor acceptor(io, endpoint);

        std::cout << "Listening on 127.0.0.1:9000" << std::endl;

        // acceptor 负责监听，socket 负责这次连接的数据传输
        tcp::socket socket(io);
        acceptor.accept(socket);

        std::array<std::uint8_t, 256> buffer{};

        for (;;) {
            boost::system::error_code ec;
            std::size_t n = socket.read_some(asio::buffer(buffer), ec);

            if (n > 0) {
                std::cout << "Received " << n << " bytes" << std::endl;

                // 只返回实际收到的 n 字节
                asio::write(socket, asio::buffer(buffer.data(), n));
            }

            if (ec == asio::error::eof) {
                break;  // 对方正常结束发送，数据已读完
            }

            if (ec) {
                throw boost::system::system_error(ec);
            }
        }

        std::cout << "Client disconnected" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
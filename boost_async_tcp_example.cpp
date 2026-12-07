#include <boost/asio.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <iostream>

using boost::asio::ip::tcp;
using boost::asio::awaitable;
using boost::asio::co_spawn;
using boost::asio::detached;
using boost::asio::use_awaitable;
using socket_t = tcp::socket;



awaitable<void> echo(socket_t socket)
{
    try {
    char data[1024];
    for (;;) {
        // 异步接收
        std::size_t n = co_await socket.async_read_some(
            boost::asio::buffer(data),
            use_awaitable);
        
        // 异步回显
        co_await async_write(
            socket,
            boost::asio::buffer(data, n),
            use_awaitable);
    }


    } catch (std::exception& e) {
        std::cout << "echo Exception: " << e.what() << "\n";
    }
}



awaitable<void> listener()
{
    auto executor = co_await boost::asio::this_coro::executor;
    tcp::acceptor acceptor(
        executor,
        {tcp::v4(), 8080}
    );

    for (;;) {
        tcp::socket socket = co_await acceptor.async_accept(use_awaitable);
        co_spawn(executor, echo(std::move(socket)), detached);
    }
}



int main() {
    try {
        boost::asio::io_context io_context(1);
        co_spawn(io_context, listener(), detached);
        io_context.run();
    } catch (std::exception& e) {
        std::cout << "Exception: " << e.what() << "\n";
    }
}
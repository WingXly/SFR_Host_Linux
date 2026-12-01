#pragma once
#include <boost/asio.hpp>
#include <iostream>

using namespace boost::asio;
using ip::tcp;


namespace Socket
{
    class TcpServer
    {
        public:
            TcpServer();
            ~TcpServer() = default;
        
        private:
            io_context ioc;
            tcp::acceptor acceptor;
    };
}
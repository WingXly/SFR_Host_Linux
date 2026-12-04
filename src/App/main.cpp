#include "processor.hpp"
#include "Frame/syncTcp.hpp"
#include "system.hpp"
#include <iostream>
#include <cstdint>
#include <thread>
#include <vector>

namespace Main {

using boost::asio::error::interrupted;



void on_frame_parsed(const std::vector<uint8_t>& payload)
{
    // 数据包
    if (payload.size() == 4) {
        float angle = DataIO::make_bigEndian_data(payload[0], payload[1]);
        float dist = DataIO::make_bigEndian_data(payload[2], payload[3]);

        std::cout << "angle: " << angle << "\n" << "dist: " << dist << std::endl;
    }
}



void _conn_handler(TCP::Conn&& conn)
{
    DataIO::Parser parser(on_frame_parsed);
    std::vector<char> buf(1024, '\0');

    while (1)
    {
        // 接收
        TCP::IOData_t R = conn.op.recv(buf);
        if (!System::ok && R.ec == interrupted) break; // 按下Ctrl+C视为正常退出
        else if (R.ec) {
            std::cerr << "接收数据时中断:" << R.ec.message() << std::endl;
            conn.op.close();
            return;
        }

        // 处理
        if (R.size > 0) {
            parser.feed_all(buf.data(), R.size);

            // 回显
            const char ACK[] = "received";
            R = conn.op.send(ACK, sizeof(ACK)-1);
            if (!System::ok && R.ec == interrupted) break;
        }
    }
}



// 测试用例：AA 55 05 11 94 01 F4 75 0D
auto main() -> int
{
    System::set_sigint_handler();

    try {
        TCP::Server server("127.0.0.1", 8080);
        std::vector<std::jthread> connections;

        while(1) {
            std::cout << "等待TCP连接..." << std::endl;
            TCP::Conn conn = server.listen();
            std::cout << "TCP建链成功" << std::endl;

            connections.emplace_back(_conn_handler, std::move(conn));
            /* 
             * jthread() 会将传入的参数先完美转发（std::forward）到子线程，再在子线程中将它以右值引用的形式保存，由此保证主线程与子线程的环境隔离
             * 但是，完美转发一个对象实际上就是把它深拷贝一份，而 TCP::Conn 的拷贝构造函数 = delete
             * 所以此处必须用 std::move()，把它的右值引用完美转发到子线程
             * 
             * std::move() 的作用是：剥离掉传入对象的所有引用，然后强制给它套上一层右值引用，
             * 因此 std::move(conn) 的类型是 TCP::Conn&&
             *
             * 由于jthread会把完美转发到子线程的参数在子线程中以右值引用的形式保存，
             * 即传入的参数在子线程中变为 std::move(TCP::Conn)&& 类型，也就是 TCP::Conn&& && 类型
             * 这导致了引用折叠：
             *      T& &    折叠为  T&
             *      T& &&   折叠为  T&
             *      T&& &   折叠为  T&
             *      T&& &&  折叠为  T&&
             * 最终，TCP::Conn&& && 会折叠成 TCP::Conn&&
             * 也就是说，最终传入 _conn_handler() 的参数类型会变成 TCP::Conn&&
             * 
             * 假设 _conn_handler() 实参（也就是传给它的参数）名为 a，_conn_handler() 的形参名为b
             * 1. 如果此时 b 的参数类型为 TCP::Conn&&
             *      b 和 a 会共同引用那个 jthread() 完美转发来的 TCP::Conn&& 变量
             * 2. 如果此时 b 的参数类型为 TCP::Conn
             *      会触发 b(a) 构造函数，由于a是右值所以这是一个移动构造函数
             * 3. 如果此时 b 的参数类型为 TCP::Conn&
             *      无法使用右值来构造一个非const左值，会直接报错
             */

            std::cout << "断开连接" << std::endl;
        }
    }
    catch (const boost::system::system_error& e) {
        if (!System::ok && e.code() == interrupted) {
            std::cout << "手动退出" << std::endl;
            return 0;
        }

        std::cerr << "TCP错误: " << e.what() << '\n';
        return 1;
    }
}

}





int main()
{
    Main::main();
}
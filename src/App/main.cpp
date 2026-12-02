#include "processor.hpp"
#include "Frame/syncTcp.hpp"
#include "system.hpp"

#include <iostream>
#include <cstdint>
#include <deque>



auto on_frame_parsed(std::deque<uint8_t>& payload) -> void
{
    // 数据包
    if (payload.size() == 4) {
        uint8_t pl[4] = {};
        for (int i = 0; i < 4; i++) {
            pl[i] = payload.front();
            payload.pop_front();
        }

        auto angle = DataIO::bigEndian_data_parser(pl[0], pl[1]);
        auto dist = DataIO::bigEndian_data_parser(pl[2], pl[3]);

        std::cout << "angle: " << angle << "\n" << "dist: " << dist << std::endl;
    }
}



// 0xAA, 0x55, 0x05, 0x11, 0x94, 0x01, 0xF4, 0x75, 0x0D
auto main() -> int
{
    System::set_sigint_handler();

    auto& parser = DataIO::Parser::instance();
    parser.register_callback(on_frame_parsed);

    try
    {
        TCP::Server server("127.0.0.1", 8080);

        std::cout << "等待TCP连接..." << std::endl;
        TCP::Conn conn = server.listen();

        static std::vector<char> buf(1024, '\0');
        while (1)
        {
            // 接收
            TCP::IOData_t R = conn.recv(buf);
            if (!System::keep_running && R.ec == boost::asio::error::interrupted) break; // 按下Ctrl+C视为正常退出
            else if (R.ec) {
                std::cerr << "接收数据时中断:" << R.ec.message() << std::endl;
                conn.close();
                return 1;
            }

            // 处理
            if (R.size > 0) {
                parser.feed_all(
                    reinterpret_cast<uint8_t*>(buf.data()),
                    R.size
                );

                // 回显
                const char* ACK = "received";
                R = conn.send(ACK, sizeof(ACK));
                if (!System::keep_running && R.ec == boost::asio::error::interrupted) break;
                else if (R.ec) {
                    std::cerr << "发送数据时中断:" << R.ec.message() << std::endl;
                    std::cout << "未发送的字节数: " << sizeof(ACK) - R.size << std::endl;
                    conn.close();
                    return 1;
                }
            }
        }
        std::cout << "连接结束" << std::endl;
    }
    
    catch (const boost::system::system_error& e)
    {
        if (!System::keep_running && e.code() == boost::asio::error::interrupted) {
            std::cout << "手动退出" << std::endl;
            return 0;
        }

        std::cerr << "TCP错误: " << e.what() << '\n';
        return 1;
    }
}

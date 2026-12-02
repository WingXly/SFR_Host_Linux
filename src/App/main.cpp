#include "processor.hpp"
#include "Frame/syncTcp.hpp"
#include "system.hpp"

#include <iostream>
#include <cstdint>
#include <deque>

static int count = 1;

void on_frame_parsed(std::deque<uint8_t>& payload)
{
    // 数据包
    if (payload.size() == 4) {
        uint8_t pl[4] = {};
        for (int i = 0; i < 4; i++) {
            pl[i] = payload.front();
            payload.pop_front();
        }

        float angle = DataIO::bigEndian_data_parser(pl[0], pl[1]);
        float dist = DataIO::bigEndian_data_parser(pl[2], pl[3]);

        std::cout << "第 " << count++ << " 帧" << std::endl;
        std::cout << "angle: " << angle << "\n" << "dist: " << dist << std::endl;
    }
}



void _conn_handler(TCP::Conn& conn)
{
    DataIO::Parser parser;
    parser.register_callback(on_frame_parsed);

    static std::vector<char> buf(1024, '\0');

    while (1)
    {
        // 接收
        TCP::IOData_t R = conn.recv(buf);
        if (!System::keep_running && R.ec == boost::asio::error::interrupted) break; // 按下Ctrl+C视为正常退出
        else if (R.ec) {
            std::cerr << "接收数据时中断:" << R.ec.message() << std::endl;
            conn.close();
            return;
        }

        // 处理
        if (R.size > 0) {
            parser.feed_all(
                reinterpret_cast<uint8_t*>(buf.data()),
                R.size
            );

            // 回显
            const char ACK[] = "received";
            R = conn.send(ACK, sizeof(ACK)-1);
            if (!System::keep_running && R.ec == boost::asio::error::interrupted) break;
        }
    }
}



// 0xAA, 0x55, 0x05, 0x11, 0x94, 0x01, 0xF4, 0x75, 0x0D
auto main() -> int
{
    System::set_sigint_handler();

    try {
        while(1) {
            TCP::Server server("127.0.0.1", 8080);

            std::cout << "等待TCP连接..." << std::endl;
            TCP::Conn conn = server.listen();
            std::cout << "TCP建链成功" << std::endl;

            _conn_handler(conn);

            std::cout << "断开连接" << std::endl;
        }
    }
    catch (const boost::system::system_error& e) {
        if (!System::keep_running && e.code() == boost::asio::error::interrupted) {
            std::cout << "手动退出" << std::endl;
            return 0;
        }

        std::cerr << "TCP错误: " << e.what() << '\n';
        return 1;
    }
}

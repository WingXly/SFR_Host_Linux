#include "processor.hpp"
#include "Frame/socket.hpp"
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




auto main() -> int
{
    System::set_sigint_handler();

    auto& parser = DataIO::Parser::instance();
    parser.register_callback(on_frame_parsed);

    TCP::Server sock("127.0.0.1", 8080);
    if (!sock.open()) {
        std::cerr << "TCP建链失败" << std::endl;
        return 1;
    }

    static std::string buf = "";
    buf.resize(1024);
    while (System::keep_running)
    {
        TCP::IOData_t R = sock.recv(buf);

        if (R.ec) {
            std::cerr << "接收数据异常:" << R.ec.message() << std::endl;
            return 1;
        }

        if (R.size > 0) {
            parser.feed_all(
                reinterpret_cast<uint8_t*>(buf.data()),
                R.size
            );
        }
    }

    printf("手动退出\n");
}

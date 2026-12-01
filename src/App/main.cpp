#include "processor.hpp"
#include "Frame/devices.hpp"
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

    Device::Serial ch20("/dev/ttyUSB0");
    if (!ch20.alive()) {
        return 1;
    }

    static uint8_t buf[256] = {};
    while (System::keep_running && ch20.alive()) {
        ssize_t n = ch20.read(buf, sizeof(buf));
        if (n > 0) {
            parser.feed_all(buf, static_cast<int>(n));
        }
        else if (n == -1) {
            if (errno == EINTR) {
                continue;
            } else {
                std::perror("读取串口失败");
                ch20.close();
                return 1;
            }
        }
        else {
            fprintf(stderr, "串口连接已结束\n");
            ch20.close();
            return 1;
        }
    }

    printf("手动退出\n");
}

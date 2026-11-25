#include "processor.hpp"

#include <iostream>
#include <cstdint>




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
    std::cout << "已启动" << std::endl;

    auto& parser = DataIO::Parser::instance();
    parser.register_callback(on_frame_parsed);

    uint8_t data1[] = {0xAA, 0x55, 0x05, 0x11, 0x94, 0x01, 0xF4, 0x75};
    uint8_t data2[] = {0x0D, 0xAA, 0x55, 0x05, 0x11, 0x94, 0x01, 0xF4, 0x75, 0x0D};

    parser.feed_all(data1, sizeof(data1));
    parser.feed_all(data2, sizeof(data2));
}

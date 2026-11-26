#include "processor.hpp"
#include "devices.hpp"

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

    /* 测试用例
    uint8_t data1[] = {0xAA, 0x55, 0x05, 0x11, 0x94, 0x01, 0xF4, 0x75};
    uint8_t data2[] = {0x0D, 0xAA, 0x55, 0x05, 0x11, 0x94, 0x01, 0xF4, 0x75, 0x0D};

    parser.feed_all(data1, sizeof(data1));
    parser.feed_all(data2, sizeof(data2));
    */

    Device::Serial stm32("/dev/ttyUSB0");

    static std::uint8_t buf[256] = {};
    for (;;) {
        auto n = read(stm32.fd, buf, sizeof(buf)); // 因为设置了 VMIN=1，如果没有数据，程序会卡在这里（阻塞），直到读到数据或出错。

        if (n > 0) {
            parser.feed_all(buf, static_cast<int>(n));
        }
        else if (n == -1) {
            if (errno == EINTR) {
                continue;
            } else {
                std::perror("read serial port");
                stm32.close_();
                return 1;
            }
        }
        else {
            fprintf(stderr, "串口连接已结束\n");
            stm32.close_();
            return 1;
        }
    }
}

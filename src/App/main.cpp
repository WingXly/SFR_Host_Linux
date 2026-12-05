#include "Frame/devices.hpp"
#include "processor.hpp"
#include "Frame/syncTcp.hpp"
#include "system.hpp"
#include "log.hpp"

#include <iostream>
#include <cstdint>
#include <thread>
#include <vector>
#include <fstream>
#include <format>


namespace Main {

using boost::asio::error::interrupted;



// TODO: 将解析出来的数据存储到文件中。文件的声明先于parser的声明，因此文件的析构后于parser的析构

void _conn_handler(TCP::Conn&& conn)
{
    // 获取进程编号
    auto thread_attr = std::this_thread::get_id();
    unsigned int tid = std::hash<std::thread::id>{}(thread_attr);

    // 设置日志及其文件夹路径
    std::string dir  = std::format("logs/{}", Infomation::today());
    std::string path = std::format("{}/{}.log", dir, tid);
    auto log = Infomation::create_logfile(dir, path);

    // 配置解析器与解析函数
    unsigned int frame_count = 0;
    DataIO::Parser parser {
        [&](const std::vector<uint8_t>& payload)
        {
            // 数据包
            if (payload.size() == 4) {
                float angle = DataIO::make_bigEndian_data(payload[0], payload[1]);
                float dist = DataIO::make_bigEndian_data(payload[2], payload[3]);
                std::cout << tid << "> 第" << ++frame_count << "帧: " << std::endl;
                std::cout << "angle: " << angle << std::endl;
                std::cout << "dist: "  << dist  << std::endl;
                log << tid << ": " << frame_count << "$ " << angle << "," << dist << std::endl;
            }
        }
    };

    // 线程主要任务
    std::vector<char> buf(1024, '\0');
    while (System::ok)
    {
        // 接收
        TCP::IOData_t R = conn.op.recv(buf);
        if (!System::ok && R.ec == interrupted) break; // 按下Ctrl+C视为正常退出
        else if (R.ec) {
            std::cerr << tid << "> 接收数据时中断:" << R.ec.message() << std::endl;
            conn.op.close();
            log.close();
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
int main_from_tcp()
{
    try {
        TCP::Server server("127.0.0.1", 8080);
        std::vector<std::jthread> connections;

        std::cout << "等待TCP连接..." << std::endl;
        while(System::ok) {
            TCP::Conn conn = server.listen();
            std::cout << "TCP建链成功" << std::endl;

            connections.emplace_back(_conn_handler, std::move(conn));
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
    return 0;
}



// 测试用例：AA 55 05 11 94 01 F4 75 0D
int main_from_usb()
{
    try {
        Device::Serial usb("/dev/tty0");
        if (!usb.alive()) {
            std::cerr << "USB串口打开失败" << std::endl;
            return 1;
        }

        // 启用日志
        auto ymd = Infomation::today();
        std::string dir  = std::format("logs/{}", ymd);
        std::string path = std::format("{}/usb.log", dir);
        auto log = Infomation::create_logfile(dir, path);

        // 配置解析器与解析函数
        unsigned int frame_count = 0;
        DataIO::Parser parser {
            [&](const std::vector<uint8_t>& payload)
            {
                // 数据包
                if (payload.size() == 4) {
                    float angle = DataIO::make_bigEndian_data(payload[0], payload[1]);
                    float dist = DataIO::make_bigEndian_data(payload[2], payload[3]);
                    std::cout << "第" << ++frame_count << "帧: " << std::endl;
                    std::cout << "angle: " << angle << std::endl;
                    std::cout << "dist: "  << dist  << std::endl;
                    log << frame_count << "$ " << angle << "," << dist << std::endl;
                }
            }
        };

        // 开始记录
        std::uint8_t buf[256] = {};
        while(System::ok) {
            ssize_t s = usb.read(buf, sizeof(buf));

            if (s == -1) {
                if (errno == EINTR) continue;
                std::cerr << "读取数据时异常" << std::endl;
                log << "读取数据时异常" << std::endl;
                usb.close();
                return 1;
            } else if (s == 0) {
                std::cout << "串口连接已结束" << std::endl;
                log << "串口连接已结束" << std::endl;
            }

            parser.feed_all(buf, strlen(reinterpret_cast<char*>(buf)));
        }
    }
    catch (const boost::system::error_code& e) {
        if (!System::ok && errno == EINTR) {
            std::cout << "手动退出" << std::endl;
            return 0;
        }

        std::cerr << "USB串口异常: " << e.what() << '\n';
        return 1;
    }
    return 0;
}





} int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "请指定数据来自TCP或USB" << std::endl;
        return 0;
    }

    System::set_sigint_handler();

    if (strcmp(argv[1], "tcp") == 0) {
        return Main::main_from_tcp();
    } else if (strcmp(argv[1], "usb") == 0) {
        return Main::main_from_usb();
    } else {
        std::cout << "未找到指定的方法" << std::endl;
    }
    
}
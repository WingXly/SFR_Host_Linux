#include "Frame/devices.hpp"
#include "processor.hpp"
#include "Frame/myTcp.hpp"
#include "system.hpp"
#include "log.hpp"

#include <atomic>
#include <iostream>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include <format>
#include <cstdlib>
#include <span>

namespace Main {




struct Measurement {
    uint16_t angle;
    uint16_t dist;  
    bool     updated;
};


struct ThreadContainer {
    std::jthread                        self;
    std::shared_ptr<std::atomic<bool>>  join_request;
};




void _conn_handler(std::stop_token stoken,
                   DataIO::TCP2::Conn&& conn,
                   std::shared_ptr<std::atomic<bool>> join_request)
{
    // 设置 stop_token 回调函数
    std::stop_callback cb(stoken, [&]() {
        conn.shutdown();
        *join_request = true;
    });

    // 获取进程编号
    auto thread_attr = std::this_thread::get_id();
    unsigned long tid = std::hash<std::thread::id>{}(thread_attr);

    try {
        // 设置日志及其文件夹路径
        std::string dir  = std::format("logs/{}", Infomation::today());
        std::string path = std::format("{}/{}.log", dir, tid);
        auto log = Infomation::create_logfile(dir, path);
        
        // 配置解析器与解析函数
        unsigned int frame_count = 0;
        DataIO::Parser parser {[&](const std::vector<uint8_t>& payload)
        {
            // 数据包
            if (payload.size() == 4) {
                Measurement R = {};
                // 制作数据
                R.angle = DataIO::make_bigEndian_data(payload[0], payload[1]);
                R.dist  = DataIO::make_bigEndian_data(payload[2], payload[3]);
                R.updated = true;
                std::cout << tid << "> 第" << ++frame_count << "帧: " << std::endl;
                std::cout << "angle: " << R.angle << std::endl;
                std::cout << "dist: "  << R.dist  << std::endl;
                log << std::format("{}: {}$ {}, {}", tid, frame_count, R.angle, R.dist) << std::endl;
                // 回显
                std::string sendData;
                if (R.updated) {
                    sendData = std::to_string(R.angle) + "," + std::to_string(R.dist);
                    R.updated = false;
                } else {
                    sendData = "received";
                }
                conn.send(
                    sendData.c_str(),
                    sendData.size()
                );
            }
        }};

        // 线程主要任务
        std::array<std::uint8_t, 1024>  buf = {};
        std::span<uint8_t>              buf_span_uint8(buf);
        std::span<char>                 buf_span_char(reinterpret_cast<char*>(buf.data()), buf.size());
        while (System::ok) {
            // 接收
            std::size_t recv_size = conn.generate(buf_span_char);
            if (recv_size == 0) throw std::runtime_error("连接已结束"); 

            // 处理
            parser.feed_all(buf_span_uint8, recv_size);
        }

    } catch (const DataIO::Error& e) {
        if (!System::ok) {
            std::cerr << "主动退出" << std::endl;
        } else {
            std::cerr << tid << "> 通信错误: " << e.what() << std::endl;
        }

    } catch (const Infomation::Error& e) {
        std::cerr << tid << "> 日志错误: " << e.what() << std::endl;

    } catch (const std::runtime_error& e) {
        std::cerr << tid << "> 接收数据时中断: " << e.what() << std::endl;
    }

    *join_request = true;
}




// 测试用例：AA 55 05 11 94 01 F4 75 0D
int main_from_tcp()
{
    DataIO::TCP2::Service server(INADDR_ANY, 8080);
    std::vector<Main::ThreadContainer> connections = {};
    std::cout << "等待TCP连接..." << std::endl;

    try {
        while(System::ok) {
            // 抹去无用线程
            std::erase_if(connections, [](Main::ThreadContainer& t) {
                return t.join_request->load();
            });

            // 监听
            DataIO::TCP2::Conn conn = server.listen(5);
            std::cout << "TCP建链成功" << std::endl;
            
            // 创建线程
            auto JR = std::make_shared<std::atomic<bool>>(false);
            connections.emplace_back(ThreadContainer{
                std::jthread(_conn_handler, std::move(conn), JR),
                JR
            });
        }

    } catch (const DataIO::Error& e) {
        if (!System::ok) {
            std::cerr << "主动退出" << std::endl;
            return 0;
        } else {
            std::cerr << "TCP错误: " << e.what() << '\n';
            return 1;
        }

    } catch (const std::exception& e) {
        std::cerr << "连接失败: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}





// 测试用例：AA 55 05 11 94 01 F4 75 0D
int main_from_usb()
{
    DataIO::Device::Serial usb("/dev/ttyUSB0");
    if (!usb.alive()) throw std::runtime_error("USB串口打开失败");

    // 启用日志
    std::string dir  = std::format("logs/{}", Infomation::today());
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
                float dist  = DataIO::make_bigEndian_data(payload[2], payload[3]);
                std::cout << "第" << ++frame_count << "帧: " << std::endl;
                std::cout << "angle: " << angle << std::endl;
                std::cout << "dist: "  << dist  << std::endl;
                log << frame_count << "$ " << angle << "," << dist << std::endl;
            }
        }
    };

    // 开始记录
    std::array<std::uint8_t, 256>   buf = {};
    std::span<uint8_t>              buf_span_uint8(buf);
    std::span<char>                 buf_span_char(reinterpret_cast<char*>(buf.data()), buf.size());
    try {
        while(System::ok) {
            ssize_t s = usb.generate(buf_span_char);

            if (s == -1) {
                const int errno_bak = errno;
                if (errno_bak == EINTR) continue;
                log << "读取数据时异常: errno=" << errno_bak << std::endl;
                throw std::runtime_error("读取数据时异常: errno=" + std::to_string(errno_bak));
            } else if (s == 0) {
                log << "串口连接已结束" << std::endl;
                throw std::runtime_error("串口连接已结束");
            }

            parser.feed_all(buf_span_uint8, static_cast<size_t>(s));
        }

    } catch (const Infomation::Error& e) {
        std::cerr << e.what() << std::endl;
        return 1;
        
    } catch (const std::runtime_error& e) {
        if (!System::ok) {
            std::cerr << "主动退出" << std::endl;
            return 0;
        } else {
            std::cerr << "USB串口异常: " << e.what() << '\n';
            return 1;
        }
    }

    return 0;
}





} int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "请指定数据来自TCP或USB" << std::endl;
        return 0;
    }

    System::set_sigint_handler();

    try {
        if (strcmp(argv[1], "tcp") == 0) {
            return Main::main_from_tcp();
        } else if (strcmp(argv[1], "usb") == 0) {
            return Main::main_from_usb();
        } else {
            std::cout << "未找到指定的方法" << std::endl;
        }

    } catch (const std::exception& e) {
        std::cerr << "发生错误: " << e.what() << std::endl;
        return 1;
    }
}

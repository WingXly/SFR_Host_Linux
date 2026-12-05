#include "Frame/devices.hpp"
#include "processor.hpp"
#include "Frame/syncTcp.hpp"
#include "system.hpp"
#include <iostream>
#include <cstdint>
#include <system_error>
#include <thread>
#include <vector>
#include <fstream>
#include <chrono>
#include <format>
#include <filesystem>

namespace Main {

namespace fs = std::filesystem;
namespace chrono = std::chrono;
using boost::asio::error::interrupted;



// TODO: 将解析出来的数据存储到文件中。文件的声明先于parser的声明，因此文件的析构后于parser的析构

void _conn_handler(TCP::Conn&& conn)
{
    // 获取进程编号
    auto thread_attr = std::this_thread::get_id();
    unsigned int tid = std::hash<std::thread::id>{}(thread_attr);
    
    // 获取当前日期
    auto now = chrono::system_clock::now();     // 1. 获取当前时间点
    auto today = chrono::floor<chrono::days>(now);      // 2. 将其“向下取整”到天，得到“今天”的起点
    chrono::year_month_day ymd {today};                 // 3. 转换为 year_month_day 类型

    // 设置日志及其文件夹路径
    std::string dir  = std::format("logs/{}", ymd);
    std::string path = std::format("{}/{}.log", dir, tid);

    // 确保目录存在
    if (!fs::exists(dir)) {
        std::error_code ec;
        fs::create_directories(dir, ec);
        if (ec) {
            std::cerr << tid << ": 日志所需目录不存在且创建失败" << ec.message() << std::endl;
            return; 
        }
    }

    // 创建并打开日志文件
    std::ofstream log(path, std::ios::app);
    if (!log) {
        std::cerr << tid << ": 创建日志文件失败！" << std::endl;
        return;
    }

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



int main_from_usb()
{
    try {
        Device::Serial usb("/dev/tty0");
        if (!usb.alive()) {
            std::cerr << "USB串口打开失败" << std::endl;
            return 1;
        }

        // 启用日志
        auto now = chrono::system_clock::now();     // 1. 获取当前时间点
        auto today = chrono::floor<chrono::days>(now);      // 2. 将其“向下取整”到天，得到“今天”的起点
        chrono::year_month_day ymd {today};                 // 3. 转换为 year_month_day 类型
        // 设置日志及其文件夹路径
        std::string dir  = std::format("logs/{}", ymd);
        std::string path = std::format("{}/usb.log", dir);
        // 确保目录存在
        if (!fs::exists(dir)) {
            std::error_code ec;
            fs::create_directories(dir, ec);
            if (ec) {
                std::cerr << "日志所需目录不存在且创建失败" << ec.message() << std::endl;
                return 1; 
            }
        }
        // 创建并打开日志文件
        std::ofstream log(path, std::ios::app);
        if (!log) {
            std::cerr << "创建日志文件失败！" << std::endl;
            return 1;
        }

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
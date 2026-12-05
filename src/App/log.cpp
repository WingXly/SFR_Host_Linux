#include "log.hpp"
#include <format>
#include <filesystem>
#include <fstream>


auto Infomation::today() -> std::chrono::year_month_day
{
    // 获取当前日期
    auto now = chrono::system_clock::now();     // 1. 获取当前时间点
    auto today = chrono::floor<chrono::days>(now);      // 2. 将其“向下取整”到天，得到“今天”的起点
    chrono::year_month_day ymd {today};                 // 3. 转换为 year_month_day 类型
    return ymd;
}


auto Infomation::create_logfile(std::string dir, std::string file_name) -> std::ofstream
{
    // 确保目录存在
    if (!fs::exists(dir)) {
        std::error_code ec;
        fs::create_directories(dir, ec);
        if (ec) {
            std::cerr << "日志所需目录不存在且创建失败" << ec.message() << std::endl;
            std::exit(1);
        }
    }

    // 创建并打开日志文件
    std::ofstream log(file_name, std::ios::app);
    if (!log) {
        std::cerr << "创建日志文件失败！" << std::endl;
        std::exit(1);
    }

    return log;
}

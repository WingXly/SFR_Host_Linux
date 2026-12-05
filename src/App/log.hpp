#pragma once
#include <fstream>
#include <iostream>
#include <chrono>

namespace Infomation
{
    namespace fs = std::filesystem;
    namespace chrono = std::chrono;

    auto today() -> chrono::year_month_day;
    auto create_logfile(std::string dir, std::string file_name) -> std::ofstream;
}
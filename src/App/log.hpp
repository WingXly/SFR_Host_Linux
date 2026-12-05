#pragma once
#include <fstream>
#include <iostream>
#include <chrono>

namespace Infomation
{
    namespace fs = std::filesystem;
    namespace chrono = std::chrono;


    class Error : public std::runtime_error {
        public:
            explicit Error(const std::string& msg):
                std::runtime_error(msg)
            { }              

            Error(const std::string& msg, int code):
                std::runtime_error(msg),
                error_code_(code)
            { }
        
            int code() const { return error_code_; }
        
        private:
            int error_code_ = 0;
    };


    auto today() -> chrono::year_month_day;
    auto create_logfile(std::string dir, std::string file_name) -> std::ofstream;
}
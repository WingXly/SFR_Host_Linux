#pragma once
#include "Abc/data_source.hpp"
#include <cstdint>
#include <cstdio>
#include <termios.h>
#include <iostream>


namespace DataIO::Device
{
    class Serial : public DataIO::ISource
    {
        private:
            const std::string   port;
            termios             tty{}; // 定义一个 termios 结构体，并初始化为全 0
            DataIO::File        fd_;
        public:
            Serial(const Serial&)               = delete;
            Serial& operator= (const Serial&)   = delete;
            Serial(Serial&&)                    = default;
            Serial& operator= (Serial&&)        = delete;

        public:
            Serial(const char* port_);
            ~Serial() noexcept;

        public:
            void setup();
        
        public:
            size_t generate(char* container, const size_t size) override;
            void close() override;
            bool alive() override;
    };
}

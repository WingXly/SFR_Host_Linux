#pragma once
#include <iostream>
#include <span>
#include <cstdint>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstring>
#include <cerrno>
#include <cstdio> 
#include <fcntl.h>

namespace DataIO
{
    class ISource
    {
        public: virtual ~ISource() = default;

        public: virtual bool alive() = 0;
        public: virtual auto generate(char* container, const size_t size) -> size_t = 0;
        public: virtual void close() = 0;
    };

    /* ---------- 异常类型 ---------- */

    class Error : public std::runtime_error
    {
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

    /* ---------- 文件RAII类 ---------- */

    class File
    {
        public:
            ~File() { this->reset(); }
            explicit File(int fd): fd_{fd} { }

        public:
            File(const File&)               = delete;
            File& operator=(const File&)    = delete;
            File(File&& origin): fd_{origin.fd_} { origin.fd_ = -1; }
            File& operator=(File&&)         = delete;

        public:
            auto operator*()        -> int       { return this->get(); }
            auto operator*() const  -> const int { return this->get(); }

        public:
            int get() const { return fd_; };
            void shutdown() { ::shutdown(fd_, SHUT_RDWR); }
            void reset() noexcept { if (fd_ != -1) { shutdown(); ::close(fd_); fd_ = -1;} }

        private:
            int fd_;
    };
}

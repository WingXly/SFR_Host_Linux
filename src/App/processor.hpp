#pragma once
#include <iostream>
#include <functional>
#include <vector>
#include <cstdint>

namespace DataIO
{
    typedef enum {
        HEAD1    = 0,
        HEAD2    = 1,
        LENGTH   = 2,
        PAYLOAD  = 3,
        END      = 4,
    } parser_state_t;


    class Parser
    {
        private: 
            using vector = std::vector<uint8_t>;
            using callback_t = std::function<void(const vector&)>;
            
        public: 
            ~Parser() = default;
            explicit Parser(callback_t callback);

        // 禁止拷贝，允许移动
        public:
            Parser(const Parser&)            = delete;
            Parser& operator=(const Parser&) = delete;
            Parser(Parser&&)                 = default;
            Parser& operator=(Parser&&)      = default;

        private:
            void feed(uint8_t data);

        public:
            void feed_all(uint8_t* data, size_t size);
            void feed_all(char* data, size_t size);
            void reset() noexcept;  

        private:
            parser_state_t   m_state            = HEAD1;
            uint8_t          m_expected_len     = 0;
            uint8_t          XOR                = 0;
            vector           m_payloads         = {};
            bool             m_parse_done       = false;
            callback_t       m_on_frame_parsed;
    };


    auto make_bigEndian_data(uint8_t high, uint8_t low) -> uint16_t;
}
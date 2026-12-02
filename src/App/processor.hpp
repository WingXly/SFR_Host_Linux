#pragma once
#include <iostream>
#include <functional>
#include <deque>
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
            using deque = std::deque<uint8_t>;
            using callback_t = std::function<void(deque&)>;
            
        public: 
            ~Parser() = default;
            Parser();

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
            void register_callback(callback_t on_frame_parsed);
        
        private:
            parser_state_t   m_state;
            uint8_t          m_expected_len;
            uint8_t          XOR;
            deque            m_payloads;
            bool             m_parse_done;
            callback_t       m_on_frame_parsed;
    };


    auto bigEndian_data_parser(uint8_t high, uint8_t low) -> uint16_t;
}
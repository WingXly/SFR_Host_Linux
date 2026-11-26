#pragma once

#include <deque>
#include <iostream>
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
        private: using deque = std::deque<uint8_t>;
        private: using frame_handler = void (*)(deque&);

        private:
            parser_state_t   m_state;
            uint8_t          m_expected_len;
            uint8_t          XOR;
            deque            m_payloads;
            bool             m_parse_done;
            frame_handler    m_on_frame_parsed;

        private: Parser();

        // 单例模式
        Parser(const Parser&)            = delete;
        Parser& operator=(const Parser&) = delete;
        public: static auto instance() -> Parser&;
        
        private: auto       feed(uint8_t data)                               -> void;
        public: auto        feed_all(uint8_t* data, int size)                -> void;
        public: auto        register_callback(frame_handler on_frame_parsed) -> void;
    };


    auto bigEndian_data_parser(uint8_t high, uint8_t low) -> uint16_t;
}
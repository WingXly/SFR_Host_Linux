#pragma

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
        private:
            uint8_t m_buffer[20];
            parser_state_t m_state;
            uint8_t m_expected_len;
            uint8_t XOR;
            std::deque<uint8_t> m_payloads;
            bool m_parse_done = false;

        private: Parser();

        // 采用单例模式
        Parser(const Parser&) = delete;
        Parser& operator=(const Parser&) = delete;

        public: static auto instance() -> Parser&;
        private: auto feed(uint8_t data) -> void;
        public: void feed_all(uint8_t* data, int size, void (*on_frame_parsed)(std::deque<uint8_t>));
        #define feedall(data, on_frame_parsed) feed_all(data, sizeof(data), on_frame_parsed)
    };


    auto bigEndian_data_parser(uint8_t high, uint8_t low) -> uint16_t;
}
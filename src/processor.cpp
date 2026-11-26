#include "processor.hpp"

#define FRAME_HEAD_1 0xAA
#define FRAME_HEAD_2 0x55
#define FRAME_END 0x0D




DataIO::Parser::Parser() :
    m_state(HEAD1),
    m_parse_done(false)
{

}


auto DataIO::Parser::instance() -> Parser&
{
    static Parser inst;
    return inst;
}


auto DataIO::Parser::feed(uint8_t data) -> void
{
    if (m_state == HEAD1) {
        if (data == FRAME_HEAD_1) {
            m_state = HEAD2;
        }
    }

    else if (m_state == HEAD2) {
        if (data == FRAME_HEAD_2) {
            m_state = LENGTH;
        }
        else if (data == FRAME_HEAD_1) {
            // 无需任何处理
        }
        else {
            m_state = HEAD1;
        }
    }

    else if (m_state == LENGTH) {
        if (data < 3) {
            m_state = HEAD1;
        }
        else {
            m_expected_len = data - 1;
            XOR = data;
            m_state = PAYLOAD;
        }
    }

    else if (m_state == PAYLOAD) {
        if (m_expected_len-- > 0) {
            m_payloads.push_back(data);
        }
        else {
            for (const auto &it : m_payloads) {
                XOR ^= it;
            }

            if (XOR == data) {
                m_state = END;
            }
            else {
                m_payloads.clear();
                m_state = HEAD1;
            }
        }
    }

    else if (m_state == END) {
        if (data == FRAME_END) {
            m_parse_done = true;
        }
        else {
            m_payloads.clear();
        }
        m_state = HEAD1;
    }
}


auto DataIO::Parser::feed_all(uint8_t *data, int size) -> void
{
    for (int i = 0; i < size; i++)
    {
        feed(data[i]);
        if (m_parse_done)
        {
            m_parse_done = false;
            m_on_frame_parsed(m_payloads);
            m_payloads.clear();
        }
    }
}


auto DataIO::Parser::register_callback(frame_handler on_frame_parsed) -> void
{
    m_on_frame_parsed = on_frame_parsed;
}




auto DataIO::bigEndian_data_parser(uint8_t high, uint8_t low) -> uint16_t
{
    return ((uint16_t)high << 8) + low;
}

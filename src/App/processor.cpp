#include "processor.hpp"
#include <sys/types.h>

#define FRAME_HEAD_1 0xAA
#define FRAME_HEAD_2 0x55
#define FRAME_END    0x0D




DataIO::Parser::Parser(callback_t callback):
    handler_{callback}
{ }


bool DataIO::Parser::feed(uint8_t data)
{
    switch(m_state) {
    case HEAD1:
        if (data == FRAME_HEAD_1) m_state = HEAD2;
        break;

    case HEAD2:
        if (data == FRAME_HEAD_2) m_state = LENGTH;
        else if (data != FRAME_HEAD_1) m_state = HEAD1;
        break;

    case LENGTH:
        if (data < 3) {
            m_state = HEAD1;
        } else {
            m_expected_len = data - 1;
            XOR = data;
            m_state = PAYLOAD;
        }
        break;

    case PAYLOAD:
        if (m_expected_len > 0) {
            m_payloads.push_back(data);
            XOR ^= data;
            m_expected_len -= 1;
        } else {
            if (XOR == data) {
                m_state = END;
            } else {
                m_payloads.clear();
                m_state = (data == FRAME_HEAD_1) ? HEAD2 : HEAD1;
            }
        }
        break;

    case END:
        if (data == FRAME_END)  return true;
        else                    this->reset();
        m_state = (data == FRAME_HEAD_1) ? HEAD2 : HEAD1;
        break;
    }
    return false;
}


int DataIO::Parser::feed_all(uint8_t* data, size_t size)
{
    if (size <= 0) return -1;
    int frame_count = 0;

    for (int i = 0; i < size; i++) {
        if (feed(data[i])) {
            vector frame = {};
            frame.swap(m_payloads);
            this->reset();
            handler_(frame);
            frame_count += 1;
        }
    }
    return frame_count;
}


int DataIO::Parser::feed_all(char* data, size_t size)
{
    return feed_all(reinterpret_cast<uint8_t*>(data), size);
}


auto DataIO::make_bigEndian_data(uint8_t high, uint8_t low) -> uint16_t
{
    return ((uint16_t)high << 8) + low;
}


void DataIO::Parser::reset() noexcept
{
    m_expected_len = 0;
    XOR = 0;
    m_payloads.clear();
    m_state = HEAD1;
}
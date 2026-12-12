// 二进制帧解析器单元测试（无第三方依赖）
// 覆盖：超长帧、0 长度帧、丢包、粘包、半包、校验失败、帧内伪帧头、大流量分块。

#include "App/processor.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <span>
#include <string>
#include <vector>

namespace {

using Bytes = std::vector<std::uint8_t>;

int g_checks = 0;
int g_failures = 0;
std::string g_case = "";

void fail(const char* file, int line, const std::string& what)
{
    ++g_failures;
    std::cerr << "FAIL " << g_case << " (" << file << ":" << line << "): " << what << '\n';
}

#define CHECK(cond)                                                            \
    do {                                                                       \
        ++g_checks;                                                            \
        if (!(cond)) fail(__FILE__, __LINE__, #cond);                          \
    } while (0)

template <class A, class B>
void check_eq(A a, B b, const char* ea, const char* eb, const char* file, int line)
{
    ++g_checks;
    if (!(a == b)) {
        ++g_failures;
        std::cerr << "FAIL " << g_case << " (" << file << ":" << line << "): "
                  << ea << " == " << eb
                  << " (got " << static_cast<long long>(a)
                  << " vs " << static_cast<long long>(b) << ")\n";
    }
}

#define CHECK_EQ(a, b) check_eq((a), (b), #a, #b, __FILE__, __LINE__)

// 按协议组一帧：AA 55 | N | data | XOR | 0D，N = data 长度 + 1
Bytes make_frame(const Bytes& payload)
{
    Bytes frame{0xAA, 0x55, static_cast<std::uint8_t>(payload.size() + 1)};
    std::uint8_t checksum = frame[2];
    for (std::uint8_t b : payload) {
        frame.push_back(b);
        checksum ^= b;
    }
    frame.push_back(checksum);
    frame.push_back(0x0D);
    return frame;
}

void append(Bytes& dst, const Bytes& src)
{
    dst.insert(dst.end(), src.begin(), src.end());
}

// 把 data 以 chunk 大小分块喂给解析器；chunk == 0 表示一次性喂完
void feed(DataIO::Parser& parser, Bytes& data, std::size_t chunk = 0)
{
    if (data.empty()) {
        parser.feed_all(std::span<std::uint8_t>{}, 0);
        return;
    }
    if (chunk == 0 || chunk >= data.size()) {
        parser.feed_all(std::span<std::uint8_t>(data.data(), data.size()), data.size());
        return;
    }
    for (std::size_t i = 0; i < data.size(); i += chunk) {
        const std::size_t n = std::min(chunk, data.size() - i);
        parser.feed_all(std::span<std::uint8_t>(data.data() + i, n), n);
    }
}

struct Capture {
    std::vector<Bytes> frames;
    DataIO::Parser parser{[this](const Bytes& payload) { frames.push_back(payload); }};
};

const Bytes kSamplePayload{0x11, 0x94, 0x01, 0xF4}; // 4500, 500

void test_big_endian()
{
    CHECK_EQ(DataIO::make_bigEndian_data(0x11, 0x94), 4500);
    CHECK_EQ(DataIO::make_bigEndian_data(0x01, 0xF4), 500);
    CHECK_EQ(DataIO::make_bigEndian_data(0x00, 0x00), 0);
    CHECK_EQ(DataIO::make_bigEndian_data(0xFF, 0xFF), 65535);
}

void test_valid_single_frame()
{
    Capture cap;
    Bytes frame = make_frame(kSamplePayload);
    const std::size_t n = cap.parser.feed_all(frame, frame.size());
    CHECK_EQ(n, 1u);
    CHECK_EQ(cap.frames.size(), 1u);
    if (!cap.frames.empty()) CHECK(cap.frames.front() == kSamplePayload);
}

void test_sticky_packets()
{
    Bytes stream;
    std::vector<Bytes> expected;
    for (int i = 0; i < 5; ++i) {
        Bytes p{static_cast<std::uint8_t>(i), static_cast<std::uint8_t>(i + 1),
                static_cast<std::uint8_t>(i + 2), static_cast<std::uint8_t>(i + 3)};
        expected.push_back(p);
        append(stream, make_frame(p));
    }

    Capture cap;
    feed(cap.parser, stream);
    CHECK_EQ(cap.frames.size(), expected.size());
    for (std::size_t i = 0; i < std::min(cap.frames.size(), expected.size()); ++i) {
        CHECK(cap.frames[i] == expected[i]);
    }

    // 分块喂入同样数量
    Capture chunked;
    feed(chunked.parser, stream, 7);
    CHECK_EQ(chunked.frames.size(), expected.size());
}

void test_split_frame_any_chunk()
{
    Bytes frame = make_frame(kSamplePayload);
    for (std::size_t chunk : {std::size_t{1}, std::size_t{2}, std::size_t{3}, std::size_t{5}}) {
        Capture cap;
        feed(cap.parser, frame, chunk);
        CHECK_EQ(cap.frames.size(), 1u);
        if (!cap.frames.empty()) CHECK(cap.frames.front() == kSamplePayload);
    }
}

void test_headers_inside_payload()
{
    const Bytes payload{0xAA, 0x55, 0x0D, 0x00};
    Bytes frame = make_frame(payload);
    Capture cap;
    feed(cap.parser, frame, 1);
    CHECK_EQ(cap.frames.size(), 1u);
    if (!cap.frames.empty()) CHECK(cap.frames.front() == payload);
}

void test_zero_length_frames()
{
    // 协议中 N 包含自身，0/1/2 都不可能承载数据，必须被丢弃且不能卡死状态机
    for (std::uint8_t bad_len : {std::uint8_t{0}, std::uint8_t{1}, std::uint8_t{2}}) {
        g_case = "zero_length_" + std::to_string(bad_len);
        Bytes bad{0xAA, 0x55, bad_len, 0x00, 0x0D};
        Bytes stream = bad;
        append(stream, make_frame(kSamplePayload));

        Capture cap;
        feed(cap.parser, stream, 1);
        CHECK_EQ(cap.frames.size(), 1u);
        if (!cap.frames.empty()) CHECK(cap.frames.front() == kSamplePayload);

        // 只有 0 长度帧时不应产生任何回调
        Capture alone;
        feed(alone.parser, bad, 1);
        CHECK_EQ(alone.frames.size(), 0u);
        if (!alone.frames.empty()) CHECK(false);
    }
    g_case = "zero_length_frames";
}

void test_min_length_frame()
{
    // N = 3 是协议允许的最短帧（2 字节数据区）
    Bytes payload{0x01, 0x02};
    Bytes frame = make_frame(payload);
    Capture cap;
    feed(cap.parser, frame, 1);
    CHECK_EQ(cap.frames.size(), 1u);
    if (!cap.frames.empty()) CHECK(cap.frames.front() == payload);
}

void test_max_length_frame()
{
    // N = 255，数据区 254 字节：协议允许的最长帧
    Bytes payload(254);
    for (std::size_t i = 0; i < payload.size(); ++i) {
        payload[i] = static_cast<std::uint8_t>(i * 7 + 3);
    }
    Bytes frame = make_frame(payload);
    CHECK_EQ(frame.size(), 259u); // AA 55 N + 254 + XOR 0D

    Capture cap;
    feed(cap.parser, frame, 17);
    CHECK_EQ(cap.frames.size(), 1u);
    if (!cap.frames.empty()) CHECK(cap.frames.front() == payload);

    // 超长帧之后必须还能继续解析
    Bytes tail = make_frame(kSamplePayload);
    feed(cap.parser, tail, 3);
    CHECK_EQ(cap.frames.size(), 2u);
}

void test_truncated_oversized_frame()
{
    // 声明 N=255，但数据区只到了前 10 字节：解析器必须等待，不能越界、不能回调
    Bytes payload(254);
    for (std::size_t i = 0; i < payload.size(); ++i) {
        payload[i] = static_cast<std::uint8_t>(i * 11 + 1);
    }
    std::uint8_t checksum = 255;
    for (std::uint8_t b : payload) checksum ^= b;

    Bytes stream{0xAA, 0x55, 0xFF};
    stream.insert(stream.end(), payload.begin(), payload.begin() + 10);

    Capture cap;
    feed(cap.parser, stream, 4);
    CHECK_EQ(cap.frames.size(), 0u);

    Bytes rest(payload.begin() + 10, payload.end());
    feed(cap.parser, rest, 4);
    CHECK_EQ(cap.frames.size(), 0u);

    Bytes tail{checksum, 0x0D};
    append(tail, make_frame(kSamplePayload));
    feed(cap.parser, tail, 2);
    CHECK_EQ(cap.frames.size(), 2u);
    if (!cap.frames.empty()) CHECK(cap.frames.front() == payload);
    if (cap.frames.size() > 1) CHECK(cap.frames[1] == kSamplePayload);
}

void test_dropped_bytes()
{
    Bytes valid = make_frame(kSamplePayload);
    // 0=帧头1, 1=帧头2, 4=数据字节, 7=校验, 8=帧尾
    const std::size_t drop_indices[] = {0, 1, 4, 7, 8};
    const char* names[] = {"drop_head1", "drop_head2", "drop_payload",
                           "drop_checksum", "drop_end"};
    for (int k = 0; k < 5; ++k) {
        g_case = names[k];
        Bytes damaged = valid;
        damaged.erase(damaged.begin() + static_cast<std::ptrdiff_t>(drop_indices[k]));
        Bytes stream = damaged;
        append(stream, valid);

        Capture cap;
        feed(cap.parser, stream, 1);
        CHECK_EQ(cap.frames.size(), 1u);
        if (!cap.frames.empty()) CHECK(cap.frames.front() == kSamplePayload);
    }
    g_case = "dropped_bytes";
}

void test_bad_checksum_and_end()
{
    Bytes valid = make_frame(kSamplePayload);

    {
        Bytes bad = valid;
        bad[7] ^= 0x5A;
        Bytes stream = bad;
        append(stream, valid);
        Capture cap;
        feed(cap.parser, stream, 2);
        CHECK_EQ(cap.frames.size(), 1u);
        if (!cap.frames.empty()) CHECK(cap.frames.front() == kSamplePayload);
    }

    {
        Bytes bad = valid;
        bad[8] = 0x00; // 帧尾错误
        Bytes stream = bad;
        append(stream, valid);
        Capture cap;
        feed(cap.parser, stream, 2);
        CHECK_EQ(cap.frames.size(), 1u);
        if (!cap.frames.empty()) CHECK(cap.frames.front() == kSamplePayload);
    }
}

void test_noise_and_repeated_head()
{
    Bytes stream(4096, 0x00);
    stream.push_back(0xAA); // 重复帧头1
    append(stream, make_frame(kSamplePayload));

    Capture cap;
    feed(cap.parser, stream, 64);
    CHECK_EQ(cap.frames.size(), 1u);
    if (!cap.frames.empty()) CHECK(cap.frames.front() == kSamplePayload);
}

void test_large_stream()
{
    Bytes stream;
    std::vector<Bytes> expected;
    for (int i = 0; i < 200; ++i) {
        const auto angle = static_cast<std::uint16_t>((i * 3) & 0xFFFF);
        const auto dist = static_cast<std::uint16_t>((i * 2 + 1) & 0xFFFF);
        Bytes p{static_cast<std::uint8_t>(angle >> 8), static_cast<std::uint8_t>(angle & 0xFF),
                static_cast<std::uint8_t>(dist >> 8), static_cast<std::uint8_t>(dist & 0xFF)};
        expected.push_back(p);
        append(stream, make_frame(p));
    }

    Capture cap;
    feed(cap.parser, stream, 13);
    CHECK_EQ(cap.frames.size(), expected.size());
    std::size_t mismatches = 0;
    for (std::size_t i = 0; i < std::min(cap.frames.size(), expected.size()); ++i) {
        if (cap.frames[i] != expected[i]) ++mismatches;
    }
    CHECK_EQ(mismatches, 0u);
}

void test_empty_input()
{
    Capture cap;
    CHECK_EQ(cap.parser.feed_all(std::span<std::uint8_t>{}, 0), 0u);
    CHECK_EQ(cap.frames.size(), 0u);
}

struct Case {
    const char* name;
    void (*run)();
};

const Case kCases[] = {
    {"big_endian", test_big_endian},
    {"valid_single_frame", test_valid_single_frame},
    {"sticky_packets", test_sticky_packets},
    {"split_frame_any_chunk", test_split_frame_any_chunk},
    {"headers_inside_payload", test_headers_inside_payload},
    {"zero_length_frames", test_zero_length_frames},
    {"min_length_frame", test_min_length_frame},
    {"max_length_frame", test_max_length_frame},
    {"truncated_oversized_frame", test_truncated_oversized_frame},
    {"dropped_bytes", test_dropped_bytes},
    {"bad_checksum_and_end", test_bad_checksum_and_end},
    {"noise_and_repeated_head", test_noise_and_repeated_head},
    {"large_stream", test_large_stream},
    {"empty_input", test_empty_input},
};

} // namespace

int main()
{
    int failed_cases = 0;
    for (const auto& c : kCases) {
        g_case = c.name;
        const int before = g_failures;
        c.run();
        const bool ok = (g_failures == before);
        if (!ok) ++failed_cases;
        std::cout << (ok ? "PASS " : "FAIL ") << c.name << '\n';
    }

    std::cout << "\nchecks: " << g_checks << ", failures: " << g_failures
              << ", cases: " << (sizeof(kCases) / sizeof(kCases[0]))
              << ", failed cases: " << failed_cases << '\n';
    return g_failures == 0 ? 0 : 1;
}

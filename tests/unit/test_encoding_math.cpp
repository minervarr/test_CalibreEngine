// test_encoding_math -- ties lean/EpubProofs.lean to the real code.
//  * CRC-32: ce::crc32 against the 301 values the Lean model prints (checked against Python's zlib).
//  * Text decoding: ce::decode_text on EVERY Unicode scalar value (UTF-16 LE/BE), every byte (Latin-1,
//    Windows-1252), with an independent UTF-8 encoder written here as the oracle.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string>
#include <vector>

#include "ce/crc32.hpp"
#include "ce/encoding.hpp"

namespace {

std::vector<std::uint8_t> inputBytes(std::uint32_t n) {  // same stream as lean/Vectors.lean
    std::uint32_t x = 0x9E3779B9u + n;
    std::vector<std::uint8_t> out;
    out.reserve(n);
    for (std::uint32_t i = 0; i < n; ++i) {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        out.push_back(static_cast<std::uint8_t>(x & 0xFF));
    }
    return out;
}

struct CrcVec { std::uint32_t n; std::uint32_t crc; };
const CrcVec kCrc[] = {
#include "crc32_vectors.inc"
};
const std::uint32_t kCp1252High[32] = {
#include "cp1252_expected.inc"
};

// Independent oracle: UTF-8 by the RFC 3629 table.
void utf8(std::string& o, std::uint32_t c) {
    if (c < 0x80) { o += static_cast<char>(c); }
    else if (c < 0x800) { o += static_cast<char>(0xC0 | (c >> 6)); o += static_cast<char>(0x80 | (c & 63)); }
    else if (c < 0x10000) { o += static_cast<char>(0xE0 | (c >> 12)); o += static_cast<char>(0x80 | ((c >> 6) & 63)); o += static_cast<char>(0x80 | (c & 63)); }
    else { o += static_cast<char>(0xF0 | (c >> 18)); o += static_cast<char>(0x80 | ((c >> 12) & 63)); o += static_cast<char>(0x80 | ((c >> 6) & 63)); o += static_cast<char>(0x80 | (c & 63)); }
}

void put16(std::vector<std::uint8_t>& d, std::uint32_t unit, bool le) {
    if (le) { d.push_back(unit & 0xFF); d.push_back(unit >> 8); }
    else { d.push_back(unit >> 8); d.push_back(unit & 0xFF); }
}

}  // namespace

TEST_CASE("crc32 matches the Lean model on 301 deterministic inputs") {
    for (const CrcVec& v : kCrc) {
        const auto d = inputBytes(v.n);
        REQUIRE(ce::crc32(0, d.data(), d.size()) == v.crc);
    }
}

TEST_CASE("crc32 standard check value and chunking") {
    const std::string s = "123456789";
    REQUIRE(ce::crc32(0, s.data(), s.size()) == 0xCBF43926u);
    const auto d = inputBytes(1000);
    const std::uint32_t whole = ce::crc32(0, d.data(), d.size());
    for (std::size_t cut : {0u, 1u, 7u, 8u, 63u, 64u, 500u, 999u, 1000u}) {
        std::uint32_t c = ce::crc32(0, d.data(), cut);
        c = ce::crc32(c, d.data() + cut, d.size() - cut);
        REQUIRE(c == whole);
    }
}

TEST_CASE("crc32 of a null pointer is 0 whatever the running value (documented edge case)") {
    // zlib returns the running value for an empty chunk; the wrapper returns 0 for data == nullptr.
    // Callers start from 0, where both agree; this pins the behaviour so a change is noticed.
    REQUIRE(ce::crc32(0, nullptr, 0) == 0u);
    REQUIRE(ce::crc32(0x12345678u, nullptr, 0) == 0u);
}

TEST_CASE("decode_text: every scalar value through UTF-16 LE and BE equals UTF-8") {
    for (const bool le : {true, false}) {
        std::vector<std::uint8_t> data;
        std::string expect;
        auto flush = [&] {
            REQUIRE(ce::decode_text(data, le ? "utf-16le" : "utf-16be") == expect);
            data.clear();
            expect.clear();
        };
        for (std::uint32_t c = 0x0001; c <= 0x10FFFF; ++c) {
            if (c >= 0xD800 && c <= 0xDFFF) continue;
            if (c < 0x10000) put16(data, c, le);
            else { const std::uint32_t v = c - 0x10000; put16(data, 0xD800 + (v >> 10), le); put16(data, 0xDC00 + (v & 0x3FF), le); }
            utf8(expect, c);
            if (data.size() > (1u << 20)) flush();
        }
        flush();
    }
}

TEST_CASE("decode_text: unpaired surrogates become U+FFFD") {
    const std::string repl = "\xEF\xBF\xBD";
    auto le = [](std::initializer_list<std::uint32_t> units) {
        std::vector<std::uint8_t> d;
        for (auto u : units) put16(d, u, true);
        return d;
    };
    REQUIRE(ce::decode_text(le({0xD800, 'a'}), "utf-16le") == repl + "a");    // high, then not a low
    REQUIRE(ce::decode_text(le({0xDC00}), "utf-16le") == repl);               // lone low
    REQUIRE(ce::decode_text(le({0xD800}), "utf-16le") == repl);               // high at the end
}

TEST_CASE("decode_text: Latin-1 and Windows-1252 for every byte value, alone and in runs") {
    std::vector<std::uint8_t> all;
    for (int b = 0; b < 256; ++b) all.push_back(static_cast<std::uint8_t>(b));
    std::string latin, w1252;
    for (int b = 0; b < 256; ++b) {
        utf8(latin, static_cast<std::uint32_t>(b));
        utf8(w1252, b >= 0x80 && b <= 0x9F ? kCp1252High[b - 0x80] : static_cast<std::uint32_t>(b));
    }
    REQUIRE(ce::decode_text(all, "iso-8859-1") == latin);
    REQUIRE(ce::decode_text(all, "windows-1252") == w1252);
    // long, mixed, deterministic buffers (the optimised path pre-sizes its output)
    for (std::uint32_t n : {1u, 2u, 3u, 63u, 64u, 65u, 4096u, 300001u}) {
        const auto d = inputBytes(n);
        std::string l, w;
        for (std::uint8_t b : d) {
            utf8(l, b);
            utf8(w, b >= 0x80 && b <= 0x9F ? kCp1252High[b - 0x80] : b);
        }
        REQUIRE(ce::decode_text(d, "latin1") == l);
        REQUIRE(ce::decode_text(d, "cp1252") == w);
    }
}

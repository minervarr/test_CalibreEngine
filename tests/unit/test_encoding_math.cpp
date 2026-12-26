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


namespace ref {  // verbatim copies of decode_utf16 / decode_windows_1252 before the pointer-writing rewrite (src/core/encoding.cpp)
void append_utf8(std::string &out, std::uint32_t codepoint) {
    if (codepoint <= 0x7f) { out.push_back(static_cast<char>(codepoint)); }
    else if (codepoint <= 0x7ff) { out.push_back(static_cast<char>(0xc0 | (codepoint >> 6))); out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f))); }
    else if (codepoint <= 0xffff) { out.push_back(static_cast<char>(0xe0 | (codepoint >> 12))); out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f))); out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f))); }
    else { out.push_back(static_cast<char>(0xf0 | (codepoint >> 18))); out.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f))); out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f))); out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f))); }
}
std::string utf16(const std::vector<std::uint8_t> &data, std::size_t offset, bool little_endian) {
    std::string out;
    out.reserve(data.size());
    auto read_unit = [&data, little_endian](std::size_t index) -> std::uint32_t {
        if (index + 1 >= data.size()) return 0;
        if (little_endian) return static_cast<std::uint32_t>(data[index]) | (static_cast<std::uint32_t>(data[index + 1]) << 8);
        return (static_cast<std::uint32_t>(data[index]) << 8) | static_cast<std::uint32_t>(data[index + 1]);
    };
    for (std::size_t i = offset; i + 1 < data.size(); i += 2) {
        std::uint32_t unit = read_unit(i);
        if (unit >= 0xd800 && unit <= 0xdbff) {
            if (i + 3 < data.size()) {
                const std::uint32_t low = read_unit(i + 2);
                if (low >= 0xdc00 && low <= 0xdfff) { unit = 0x10000 + ((unit - 0xd800) << 10) + (low - 0xdc00); i += 2; } else { unit = 0xfffd; }
            } else { unit = 0xfffd; }
        } else if (unit >= 0xdc00 && unit <= 0xdfff) { unit = 0xfffd; }
        append_utf8(out, unit);
    }
    return out;
}
std::uint32_t cp1252(std::uint8_t byte) {
    static constexpr std::uint32_t high[32] = {0x20ac, 0xfffd, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0xfffd, 0x017d, 0xfffd,
                                               0xfffd, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0xfffd, 0x017e, 0x0178};
    return (byte >= 0x80 && byte <= 0x9f) ? high[byte - 0x80] : byte;
}
std::string w1252(const std::vector<std::uint8_t> &data, std::size_t offset) {
    std::string out;
    for (std::size_t i = offset; i < data.size(); ++i) append_utf8(out, cp1252(data[i]));
    return out;
}
}  // namespace ref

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

TEST_CASE("decode_text: UTF-16 and Windows-1252 equal the pre-optimisation reference on random bytes, odd lengths and cut pairs") {
    std::uint32_t x = 0xC0FFEEu;
    auto next = [&x]() { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; };
    for (int it = 0; it < 6000; ++it) {
        const std::size_t len = next() % 90;
        std::vector<std::uint8_t> v(len);
        for (auto &b : v) {
            const std::uint32_t r = next();
            // bias towards surrogate halves and the Windows-1252 high range so every branch is hit
            b = (it % 3 == 0) ? static_cast<std::uint8_t>(0xd8 + (r % 8)) : (it % 3 == 1) ? static_cast<std::uint8_t>(0x80 + (r % 32)) : static_cast<std::uint8_t>(r);
        }
        // explicit encodings, no BOM sniffing in the way (a leading BOM is rare in this stream; the offset is 0 either way)
        std::vector<std::uint8_t> bom_free = v;
        if (bom_free.size() >= 2 && ((bom_free[0] == 0xff && bom_free[1] == 0xfe) || (bom_free[0] == 0xfe && bom_free[1] == 0xff))) bom_free[0] = 0x41;
        if (bom_free.size() >= 3 && bom_free[0] == 0xef && bom_free[1] == 0xbb && bom_free[2] == 0xbf) bom_free[0] = 0x41;
        if (bom_free.empty()) continue;
        CHECK(ce::decode_text(bom_free, "utf-16le") == ref::utf16(bom_free, 0, true));
        CHECK(ce::decode_text(bom_free, "utf-16be") == ref::utf16(bom_free, 0, false));
        CHECK(ce::decode_text(bom_free, "windows-1252") == ref::w1252(bom_free, 0));
    }
}

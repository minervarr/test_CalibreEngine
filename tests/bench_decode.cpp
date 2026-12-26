// bench_decode -- not a ctest. Times ce::decode_text (optimised Latin-1 / Windows-1252 paths) against the
// ORIGINAL implementation, copied here verbatim from src-epub-engine/src/core/encoding.cpp before the change
// (per-byte append_utf8 into a string that only reserved size - offset). Output equality is tested in
// tests/unit/test_encoding_math.cpp and re-checked at the start of this program.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "ce/encoding.hpp"

namespace {
void append_utf8(std::string &out, std::uint32_t codepoint) {
    if (codepoint <= 0x7f) {
        out.push_back(static_cast<char>(codepoint));
    } else if (codepoint <= 0x7ff) {
        out.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    } else if (codepoint <= 0xffff) {
        out.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
        out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    } else {
        out.push_back(static_cast<char>(0xf0 | (codepoint >> 18)));
        out.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    }
}
std::uint32_t windows_1252_codepoint(std::uint8_t byte) {
    static constexpr std::uint32_t high[32] = {
        0x20ac, 0xfffd, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160,
        0x2039, 0x0152, 0xfffd, 0x017d, 0xfffd, 0xfffd, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022,
        0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0xfffd, 0x017e, 0x0178,
    };
    if (byte >= 0x80 && byte <= 0x9f) return high[byte - 0x80];
    return byte;
}
std::string old_cp1252(const std::vector<std::uint8_t> &data, std::size_t offset) {
    std::string out;
    out.reserve(data.size() - offset);
    for (std::size_t i = offset; i < data.size(); ++i) append_utf8(out, windows_1252_codepoint(data[i]));
    return out;
}
std::string old_latin1(const std::vector<std::uint8_t> &data, std::size_t offset) {
    std::string out;
    out.reserve(data.size() - offset);
    for (std::size_t i = offset; i < data.size(); ++i) append_utf8(out, data[i]);
    return out;
}
template <class F> double best_mb_s(F f, std::size_t bytes, int reps) {
    double best = 1e30;
    for (int r = 0; r < 7; ++r) {
        auto t0 = std::chrono::steady_clock::now();
        std::size_t sink = 0;
        for (int i = 0; i < reps; ++i) sink += f().size();
        auto t1 = std::chrono::steady_clock::now();
        asm volatile("" ::"r"(sink));
        best = std::min(best, std::chrono::duration<double>(t1 - t0).count());
    }
    return static_cast<double>(bytes) * reps / best / 1e6;
}
}  // namespace

int main() {
    for (const char *mix : {"ascii-heavy (95% < 0x80)", "accented (50% >= 0x80)"}) {
        const bool ascii = mix[0] == 'a' && mix[1] == 's';
        std::vector<std::uint8_t> d(4u << 20);
        std::uint32_t x = 12345;
        for (auto &b : d) {
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            b = static_cast<std::uint8_t>(ascii ? ((x % 100) < 95 ? 0x20 + (x >> 8) % 90 : 0x80 + (x >> 8) % 128)
                                               : (x >> 8) & 0xFF);
        }
        if (ce::decode_text(d, "latin1") != old_latin1(d, 0) || ce::decode_text(d, "cp1252") != old_cp1252(d, 0)) {
            std::puts("MISMATCH: optimised output differs from the original");
            return 1;
        }
        const int reps = 8;
        for (const char *enc : {"latin1", "cp1252"}) {
            const bool l = enc[0] == 'l';
            const double a = best_mb_s([&] { return l ? old_latin1(d, 0) : old_cp1252(d, 0); }, d.size(), reps);
            const double b = best_mb_s([&] { return ce::decode_text(d, enc); }, d.size(), reps);
            std::printf("%-26s %-7s original %8.1f MB/s  optimised %8.1f MB/s  x%.2f\n", mix, enc, a, b, b / a);
        }
    }
}

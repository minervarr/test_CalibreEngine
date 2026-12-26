// SPDX-License-Identifier: AGPL-3.0-only
// gpu_latin1_test -- Latin-1 -> UTF-8 on the GPU (gpu/latin1_flags.comp, a vkc::blocks::Scan, gpu/latin1_scatter.comp) against
// the CPU decoder, byte for byte, on every Vulkan device; the formula (position = i + number of high bytes before i) is proved in
// lean/EpubProofs.lean (EpubProofs.Scan). With --bench it prints total time including both copies, small / medium / large.
// Skips (77) without Vulkan or without the compiled shaders. The CPU reference is a verbatim copy of ce::decode_latin1
// (src/core/encoding.cpp:202-222).
#undef NDEBUG
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>
#include <string>
#include <vector>

#include "vkc/blocks.hh"
#include "vkc/context.hh"

static std::string cpu_latin1(const std::vector<std::uint8_t>& data) {
    const std::uint8_t* in = data.data(); const std::size_t count = data.size(); std::size_t high = 0;
    for (std::size_t i = 0; i < count; ++i) high += in[i] >= 0x80 ? 1 : 0;
    std::string out(count + high, '\0'); char* w = out.data();
    for (std::size_t i = 0; i < count; ++i) { const std::uint8_t b = in[i];
        if (b < 0x80) *w++ = static_cast<char>(b); else { *w++ = static_cast<char>(0xc0 | (b >> 6)); *w++ = static_cast<char>(0x80 | (b & 0x3f)); } }
    return out;
}
static std::vector<std::vector<uint32_t>> g_keep;
static bool load(const std::string& p, vkc::Spirv& s) {
    std::ifstream f(p, std::ios::binary | std::ios::ate); if (!f) return false;
    const size_t n = f.tellg(); f.seekg(0); g_keep.emplace_back(n / 4); f.read(reinterpret_cast<char*>(g_keep.back().data()), n);
    s.words = g_keep.back().data(); s.count = g_keep.back().size(); return true;
}
using Clock = std::chrono::steady_clock;
static double ms(Clock::time_point a, Clock::time_point b) { return std::chrono::duration<double, std::milli>(b - a).count(); }

int main(int argc, char** argv) {
    std::string dir = EPUB_GPU_DIR; bool bench = false;
    for (int i = 1; i < argc; ++i) { if (!std::strcmp(argv[i], "--bench")) bench = true; else if (!std::strcmp(argv[i], "--spv") && i + 1 < argc) dir = argv[++i]; }
    vkc::Spirv c1, c3;
    if (!load(dir + "/latin1_flags.spv", c1) || !load(dir + "/latin1_scatter.spv", c3)) { std::printf("SKIPPED: shaders not built in %s\n", dir.c_str()); return 77; }
    auto ctx = vkc::Context::create();
    if (!ctx.ok()) { std::printf("SKIPPED: no Vulkan\n"); return 77; }
    int ran = 0; long compared = 0;
    for (const vkc::Capabilities& cap : ctx.value()->enumerate()) {
        vkc::DeviceRequirements req; req.force_index = (int)cap.index; req.cache_dir = "-";
        auto dr = ctx.value()->create_device(req); if (!dr.ok()) continue;
        vkc::Device& dev = *dr.value(); ++ran;
        auto mkk = [&](const char* nm, vkc::Spirv code, int bufs) { vkc::KernelSet ks{nm, {}}; vkc::KernelVariant v; v.name = nm; v.code = code; v.push_constant_bytes = 8; v.storage_buffers = bufs; v.local_size[0] = 256; ks.variants.push_back(v); auto k = dev.create_kernel(ks); assert(k.ok()); return std::move(k.value()); };
        auto k1 = mkk("flags", c1, 3); auto k3 = mkk("scatter", c3, 3);
        auto mk = [&](size_t bytes) { vkc::BufferDesc d; d.size = std::max<size_t>(bytes, 16); d.memory = vkc::MemoryKind::DeviceLocal; d.usage = vkc::kStorage | vkc::kTransferSrc | vkc::kTransferDst; return std::move(dev.create_buffer(d).value()); };
        auto run = [&](const std::vector<std::uint8_t>& in, double* tm) {
            const uint32_t n = (uint32_t)in.size(); const size_t inW = (n + 3) / 4 + 1, maxOutW = (2 * (size_t)n + 3) / 4 + 1;
            auto bin = mk(inW * 4), bfl = mk((size_t)n * 4 + 16), bsc = mk((size_t)n * 4 + 16), bout = mk(maxOutW * 4);
            auto scan = vkc::blocks::Scan::create(dev, vkc::blocks::ScanKind::SumU32, *bfl, *bsc, n); assert(scan.ok());
            std::vector<std::uint8_t> padded(inW * 4, 0); std::copy(in.begin(), in.end(), padded.begin());
            auto t0 = Clock::now();
            dev.upload(*bin, padded.data(), padded.size());
            const uint32_t outWords = (uint32_t)maxOutW, push[2] = {n, outWords}, g = (std::max(n, outWords) + 255) / 256;
            assert(dev.run(*k1, {g, 1, 1}, {bin.get(), bfl.get(), bout.get()}, push, 8).ok());
            assert(scan.value()->run(n).ok());
            assert(dev.run(*k3, {(n + 255) / 256, 1, 1}, {bin.get(), bsc.get(), bout.get()}, push, 8).ok());
            // total length = n + (last element of the inclusive scan): read only that word, then only the bytes that matter
            uint32_t last = 0; dev.download(*bsc, &last, 4, (size_t)(n - 1) * 4);
            std::vector<std::uint8_t> out(((size_t)n + last + 3) / 4 * 4); dev.download(*bout, out.data(), out.size());
            if (tm) *tm = ms(t0, Clock::now());
            out.resize((size_t)n + last); return std::string(out.begin(), out.end());
        };
        std::mt19937 rng(21);
        auto mkin = [&](size_t n, int mode) { std::vector<std::uint8_t> v(n); for (auto& b : v) { uint32_t r = rng(); b = mode == 0 ? (uint8_t)r : mode == 1 ? (uint8_t)(r & 0x7F) : mode == 2 ? (uint8_t)(0x80 | (r & 0x7F)) : (uint8_t)((r % 10) ? 'a' + (r >> 8) % 26 : 0xE9); } return v; };
        for (size_t n : {1u, 2u, 3u, 4u, 5u, 255u, 256u, 257u, 1000u, 65537u, 1u << 20}) for (int mode = 0; mode < 4; ++mode) {
            auto in = mkin(n, mode); const std::string ref = cpu_latin1(in); const std::string got = run(in, nullptr);
            assert(ref == got); compared += (long)n;
        }
        std::printf("  %s: ok\n", cap.name.c_str());
        if (bench) for (size_t n : {size_t(1) << 12, size_t(1) << 16, size_t(1) << 20, size_t(1) << 24}) {
            auto in = mkin(n, 3); double tc = 1e30, tg = 1e30; for (int r = 0; r < 5; ++r) { auto t0 = Clock::now(); auto s = cpu_latin1(in); tc = std::min(tc, ms(t0, Clock::now())); (void)s; }
            for (int r = 0; r < 5; ++r) { double t; run(in, &t); tg = std::min(tg, t); }
            std::printf("  bench %s %9zu bytes: CPU %8.3f ms  GPU(total, with buffers and copies) %8.3f ms\n", cap.name.c_str(), n, tc, tg);
        }
    }
    if (ran == 0) { std::printf("SKIPPED: no Vulkan device\n"); return 77; }
    std::printf("gpu_latin1_test: ok on %d device(s), %ld input bytes identical to the CPU decoder\n", ran, compared);
    return 0;
}

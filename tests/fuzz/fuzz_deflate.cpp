#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/deflate.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size) {
    try {
        const auto verified = ce::verify_raw(data, size, 1U << 20U);
        (void)verified;
    } catch (...) {
    }
    try {
        std::vector<std::uint8_t> out(64U * 1024U);
        ce::inflate_raw(data, size, out.data(), out.size());
    } catch (...) {
    }
    return 0;
}

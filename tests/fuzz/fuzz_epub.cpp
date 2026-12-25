#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#include "ce/epub.hpp"
#include "ce/log.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size) {
    const auto path = std::filesystem::temp_directory_path() / "ce_fuzz_input.epub";
    {
        std::ofstream stream(path, std::ios::binary);
        stream.write(reinterpret_cast<const char *>(data), static_cast<std::streamsize>(size));
    }
    ce::Log log(0);
    try {
        ce::EpubReader::read(path.string(), log);
    } catch (...) {
    }
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    return 0;
}

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include "ce/crc32.hpp"
#include "ce/error.hpp"
#include "ce/zip.hpp"
#include "core/deflate.hpp"
#include "support.hpp"

namespace {

std::string sample_text() {
    std::string text;
    for (int i = 0; i < 2000; ++i) {
        text += "line ";
        text += std::to_string(i);
        text += ": the quick brown fox jumps over the lazy dog\n";
    }
    return text;
}

std::size_t find_signature_from(const std::vector<std::uint8_t> &bytes, std::size_t start,
                                const std::array<std::uint8_t, 4> &signature) {
    if (start > bytes.size()) {
        return std::string::npos;
    }
    const auto found = std::search(bytes.begin() + static_cast<std::ptrdiff_t>(start), bytes.end(), signature.begin(),
                                   signature.end());
    return found == bytes.end() ? std::string::npos : static_cast<std::size_t>(found - bytes.begin());
}

std::size_t find_signature(const std::vector<std::uint8_t> &bytes, const std::array<std::uint8_t, 4> &signature) {
    return find_signature_from(bytes, 0, signature);
}

void put_u32_le(std::vector<std::uint8_t> &bytes, std::size_t offset, std::uint32_t value) {
    REQUIRE(offset + 4 <= bytes.size());
    bytes[offset] = static_cast<std::uint8_t>(value & 0xffu);
    bytes[offset + 1] = static_cast<std::uint8_t>((value >> 8) & 0xffu);
    bytes[offset + 2] = static_cast<std::uint8_t>((value >> 16) & 0xffu);
    bytes[offset + 3] = static_cast<std::uint8_t>((value >> 24) & 0xffu);
}

} // namespace

TEST_CASE("CRC-32 matches the standard check vector") {
    const std::string text = "123456789";
    REQUIRE(ce::crc32(0, text.data(), text.size()) == 0xCBF43926U);
}

TEST_CASE("raw DEFLATE round-trips and verifies size and CRC") {
    const std::string text = sample_text();
    const auto compressed = ce::deflate_raw(text.data(), text.size(), 3);
    REQUIRE(compressed.size() < text.size());

    const auto verified = ce::verify_raw(compressed.data(), compressed.size(), text.size());
    REQUIRE(verified.size == text.size());
    REQUIRE(verified.crc == ce::crc32(0, text.data(), text.size()));

    std::vector<std::uint8_t> out(text.size());
    ce::inflate_raw(compressed.data(), compressed.size(), out.data(), out.size());
    REQUIRE(std::string(out.begin(), out.end()) == text);
}

TEST_CASE("raw DEFLATE rejects a short output buffer") {
    const std::string text = sample_text();
    const auto compressed = ce::deflate_raw(text.data(), text.size(), 3);
    std::vector<std::uint8_t> out(text.size() - 1);
    REQUIRE_THROWS_AS(ce::inflate_raw(compressed.data(), compressed.size(), out.data(), out.size()), ce::Error);
}

TEST_CASE("raw DEFLATE verification rejects output beyond the declared size") {
    const std::string text = sample_text();
    const auto compressed = ce::deflate_raw(text.data(), text.size(), 3);
    REQUIRE_THROWS_AS(ce::verify_raw(compressed.data(), compressed.size(), text.size() - 1), ce::Error);
}

TEST_CASE("raw DEFLATE rejects a truncated stream") {
    const std::string text = sample_text();
    auto compressed = ce::deflate_raw(text.data(), text.size(), 3);
    compressed.resize(compressed.size() / 2);
    std::vector<std::uint8_t> out(text.size());
    REQUIRE_THROWS_AS(ce::inflate_raw(compressed.data(), compressed.size(), out.data(), out.size()), ce::Error);
}

TEST_CASE("raw DEFLATE handles empty input") {
    const auto compressed = ce::deflate_raw("", 0, 3);
    const auto verified = ce::verify_raw(compressed.data(), compressed.size(), 0);
    REQUIRE(verified.size == 0);
    REQUIRE(verified.crc == 0);
}

TEST_CASE("ZipWriter compresses and reads back text payloads") {
    ce::test::TempDir dir;
    const auto path = dir / "compressed.txtz";
    const std::string text = sample_text();

    ce::ZipWriter writer;
    writer.open(path.string());
    writer.add("book.txt", text, 3);
    writer.close();

    ce::ZipReader reader;
    reader.open(path.string());
    ce::ZipEntryInfo info;
    const auto raw = reader.read_compressed("book.txt", info);
    REQUIRE(info.method == 8);
    REQUIRE(info.uncompressed_size == text.size());
    REQUIRE(raw.size() < text.size());
    const auto stored = reader.read("book.txt");
    REQUIRE(std::string(stored.begin(), stored.end()) == text);
}

TEST_CASE("ZipReader rejects a claimed-zero DEFLATE entry that expands") {
    ce::test::TempDir dir;
    const auto path = dir / "bad-zero.txtz";
    const auto payload = ce::deflate_raw("x", 1, 3);

    ce::ZipWriter writer;
    writer.open(path.string());
    writer.add_raw("bad.txt", payload, 8, 0, 0);
    writer.close();

    ce::ZipReader reader;
    reader.open(path.string());
    REQUIRE_THROWS_AS(reader.read("bad.txt"), ce::Error);
}

TEST_CASE("ZipReader accepts a valid empty DEFLATE entry") {
    ce::test::TempDir dir;
    const auto path = dir / "empty.txtz";
    const auto payload = ce::deflate_raw("", 0, 3);

    ce::ZipWriter writer;
    writer.open(path.string());
    writer.add_raw("empty.txt", payload, 8, 0, 0);
    writer.close();

    ce::ZipReader reader;
    reader.open(path.string());
    REQUIRE(reader.read("empty.txt").empty());
}

TEST_CASE("ZipReader rejects directory-flagged entries before allocation") {
    ce::test::TempDir dir;
    const auto path = dir / "directory-flag.txtz";
    {
        ce::ZipWriter writer;
        writer.open(path.string());
        writer.add("a.txt", sample_text(), 3);
        writer.add("b.txt", sample_text(), 3);
        writer.close();
    }

    auto bytes = ce::test::read_file(path);
    const auto local = find_signature(bytes, {0x50, 0x4b, 0x03, 0x04});
    const auto first_central = find_signature(bytes, {0x50, 0x4b, 0x01, 0x02});
    REQUIRE(local != std::string::npos);
    REQUIRE(first_central != std::string::npos);

    // a.txt: claim 257 MiB but keep the directory attribute. The size cap must
    // fire before anyone allocates the declared output.
    constexpr std::uint32_t huge = 257U * 1024U * 1024U;
    put_u32_le(bytes, local + 22, huge);         // local header uncompressed size
    put_u32_le(bytes, first_central + 24, huge); // central directory size
    put_u32_le(bytes, first_central + 38, 0x10); // DOS directory attribute

    // b.txt: keep a small size but mark it as a directory with a payload. The
    // directory check must reject it rather than returning empty data.
    const auto second_central = find_signature_from(bytes, first_central + 4, {0x50, 0x4b, 0x01, 0x02});
    REQUIRE(second_central != std::string::npos);
    put_u32_le(bytes, second_central + 38, 0x10);

    {
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        REQUIRE(static_cast<bool>(stream));
        stream.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }

    ce::ZipReader reader;
    reader.open(path.string());
    try {
        (void)reader.read("a.txt");
        FAIL("expected an oversized directory entry to be rejected");
    } catch (const ce::Error &error) {
        REQUIRE(std::string(error.what()).find("too large") != std::string::npos);
    }
    try {
        (void)reader.read("b.txt");
        FAIL("expected a directory entry with a payload to be rejected");
    } catch (const ce::Error &error) {
        REQUIRE(std::string(error.what()).find("directory with a payload") != std::string::npos);
    }
}

TEST_CASE("deterministic ZipWriter output is stable") {
    ce::test::TempDir dir;
    const auto first = dir / "first.txtz";
    const auto second = dir / "second.txtz";
    const std::string text = sample_text();

    for (const auto &path : {first, second}) {
        ce::ZipWriter writer;
        writer.open(path.string());
        writer.set_deterministic(true);
        writer.add("book.txt", text, 3);
        writer.close();
    }
    REQUIRE(ce::test::read_file(first) == ce::test::read_file(second));
}

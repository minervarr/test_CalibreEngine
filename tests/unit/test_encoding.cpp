#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string>
#include <vector>

#include "ce/encoding.hpp"
#include "ce/error.hpp"

namespace {

std::vector<std::uint8_t> bytes(std::initializer_list<int> values) {
    std::vector<std::uint8_t> result;
    result.reserve(values.size());
    for (const int value : values) {
        result.push_back(static_cast<std::uint8_t>(value));
    }
    return result;
}

std::vector<std::uint8_t> bytes(const std::string &text) {
    return std::vector<std::uint8_t>(text.begin(), text.end());
}

} // namespace

TEST_CASE("decodes UTF-8 with and without a BOM") {
    REQUIRE(ce::decode_text(bytes("hello")) == "hello");
    REQUIRE(ce::decode_text(bytes({0xef, 0xbb, 0xbf, 'h', 'i'})) == "hi");
}

TEST_CASE("decodes UTF-16 with a BOM") {
    REQUIRE(ce::decode_text(bytes({0xff, 0xfe, 'h', 0x00, 'i', 0x00})) == "hi");
    REQUIRE(ce::decode_text(bytes({0xfe, 0xff, 0x00, 'h', 0x00, 'i'})) == "hi");
}

TEST_CASE("decodes UTF-16 without a BOM by inspecting the first bytes") {
    REQUIRE(ce::decode_text(bytes({'<', 0x00, '?', 0x00, 'x', 0x00, 'm', 0x00, 'l', 0x00})) == "<?xml");
    REQUIRE(ce::decode_text(bytes({0x00, '<', 0x00, '?', 0x00, 'x', 0x00, 'm', 0x00, 'l'})) == "<?xml");
    REQUIRE(ce::decode_text(bytes({'<', 0x00, 'h', 0x00, 't', 0x00, 'm', 0x00, 'l', 0x00})) == "<html");
    REQUIRE(ce::decode_text(bytes({0x00, '<', 0x00, '!', 0x00, 'D', 0x00, 'O'})) == "<!DO");
}

TEST_CASE("honours an XML declaration encoding") {
    std::string raw = "<?xml version=\"1.0\" encoding=\"windows-1252\"?><p>";
    raw.push_back(static_cast<char>(0x93));
    raw += "quoted";
    raw.push_back(static_cast<char>(0x94));
    raw += "</p>";
    const std::string text = ce::decode_text(bytes(raw));
    REQUIRE(text.find("\xe2\x80\x9cquoted\xe2\x80\x9d") != std::string::npos);
}

TEST_CASE("honours an HTML meta charset") {
    std::string raw = "<html><head><meta charset=\"windows-1252\"></head><body>caf";
    raw.push_back(static_cast<char>(0xe9));
    raw += "</body></html>";
    const std::string text = ce::decode_text(bytes(raw));
    REQUIRE(text.find("caf\xc3\xa9") != std::string::npos);
}

TEST_CASE("honours a CSS @charset rule") {
    std::string raw = "@charset \"windows-1252\";body{content:\"caf";
    raw.push_back(static_cast<char>(0xe9));
    raw += "\"}";
    const std::string text = ce::decode_text(bytes(raw));
    REQUIRE(text.find("caf\xc3\xa9") != std::string::npos);
}

TEST_CASE("decodes explicit Latin-1") {
    REQUIRE(ce::decode_text(bytes({'c', 'a', 'f', 0xe9}), "iso-8859-1") == "caf\xc3\xa9");
    REQUIRE(ce::decode_text(bytes({'c', 'a', 'f', 0xe9}), "latin1") == "caf\xc3\xa9");
}

TEST_CASE("rejects an unknown encoding") {
    REQUIRE_THROWS_AS(ce::decode_text(bytes("hello"), "klingon"), ce::Error);
}

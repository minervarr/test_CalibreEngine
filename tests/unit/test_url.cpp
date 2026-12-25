#include <catch2/catch_test_macros.hpp>

#include "ce/url.hpp"

TEST_CASE("normalizes paths") {
    REQUIRE(ce::normalize_path("./a/../b/c.xhtml") == "b/c.xhtml");
    REQUIRE(ce::normalize_path("a//b/./c") == "a/b/c");
    REQUIRE(ce::normalize_path("../a") == "a");
}

TEST_CASE("resolves hrefs relative to the document") {
    REQUIRE(ce::resolve_href("xhtml/ch1.xhtml", "../images/cover.jpg") == "images/cover.jpg");
    REQUIRE(ce::resolve_href("xhtml/ch1.xhtml", "ch2.xhtml") == "xhtml/ch2.xhtml");
    REQUIRE(ce::resolve_href("xhtml/ch1.xhtml", "#note") == "xhtml/ch1.xhtml#note");
    REQUIRE(ce::resolve_href("xhtml/ch1.xhtml", "https://example.com/a") == "https://example.com/a");
}

TEST_CASE("resolves hrefs from paths that escape the OPF directory") {
    REQUIRE(ce::resolve_href("../text/ch1.xhtml", "../../images/pic.png") == "images/pic.png");
    REQUIRE(ce::resolve_href("text/ch1.xhtml", "../images/pic.png") == "images/pic.png");
    REQUIRE(ce::resolve_href("text/ch1.xhtml", "../../images/pic.png") == "images/pic.png");
}

TEST_CASE("decodes percent escapes") {
    REQUIRE(ce::percent_decode("a%20b%2Fc") == "a b/c");
    REQUIRE(ce::percent_decode("100%") == "100%");
    REQUIRE(ce::is_external_url("https://example.com"));
    REQUIRE_FALSE(ce::is_external_url("../a/b"));
}

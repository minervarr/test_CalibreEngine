#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "ce/error.hpp"
#include "ce/xml.hpp"

TEST_CASE("splits namespace-qualified names") {
    REQUIRE(ce::local_name("dc:title") == "title");
    REQUIRE(ce::local_name("title") == "title");
    REQUIRE(ce::local_name("a:b:c") == "b:c");
    REQUIRE(ce::local_name("") == "");
}

TEST_CASE("trims surrounding whitespace") {
    REQUIRE(ce::trim("  text \n") == "text");
    REQUIRE(ce::trim("\t\r\n") == "");
}

TEST_CASE("reads attributes and text values") {
    ce::XmlDoc doc;
    doc.load("<root id='x'><dc:Title>  Hello &amp; bye </dc:Title></root>", "test.xml");
    REQUIRE(doc.root().name() == std::string("root"));
    REQUIRE(ce::attr_value(doc.root(), "id") == "x");
    REQUIRE(ce::attr_value(doc.root(), "missing") == "");

    const auto title = ce::child_local(doc.root(), "Title");
    REQUIRE(title);
    REQUIRE(ce::text_value(title) == "  Hello & bye ");
}

TEST_CASE("finds direct children and descendants by local name") {
    ce::XmlDoc doc;
    doc.load("<package><metadata><dc:title>A</dc:title><dc:title>B</dc:title></metadata>"
             "<manifest><item id='one'/></manifest></package>",
             "test.xml");

    const auto metadata = ce::child_local(doc.root(), "metadata");
    REQUIRE(metadata);
    REQUIRE(ce::children_local(metadata, "title").size() == 2);
    REQUIRE(ce::children_local(doc.root(), "item").empty());
    REQUIRE(ce::descendants_local(doc.root(), "item").size() == 1);
    REQUIRE(ce::child_local(doc.root(), "missing").empty());
}

TEST_CASE("rejects malformed XML with a ce::Error") {
    ce::XmlDoc doc;
    REQUIRE_THROWS_AS(doc.load("<root><unclosed></root>", "bad.xml"), ce::Error);
}

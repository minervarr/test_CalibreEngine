#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "ce/error.hpp"
#include "ce/html.hpp"
#include "ce/limits.hpp"
#include "ce/xml.hpp"

namespace {

std::string nested_html(std::size_t depth) {
    std::string html = "<!doctype html><html><body>";
    for (std::size_t i = 0; i < depth; ++i) {
        html += "<div>";
    }
    html += "x";
    for (std::size_t i = 0; i < depth; ++i) {
        html += "</div>";
    }
    html += "</body></html>";
    return html;
}

std::string nested_xml(std::size_t depth) {
    std::string xml = "<root>";
    for (std::size_t i = 0; i < depth; ++i) {
        xml += "<x>";
    }
    for (std::size_t i = 0; i < depth; ++i) {
        xml += "</x>";
    }
    xml += "</root>";
    return xml;
}

} // namespace

TEST_CASE("HTML parse rejects excessive nesting before traversals run") {
    ce::HtmlDoc document;
    REQUIRE_THROWS_AS(document.parse(nested_html(600)), ce::LimitError);
}

TEST_CASE("HTML parse accepts normal nesting") {
    ce::HtmlDoc document;
    REQUIRE_NOTHROW(document.parse(nested_html(100)));
    const auto body = document.body();
    REQUIRE(body.valid());
    REQUIRE(body.text_content() == "x");
}

TEST_CASE("HTML parse rejects excessive node counts") {
    std::string html = "<!doctype html><html><body>";
    for (int i = 0; i < 100; ++i) {
        html += "<p>x</p>";
    }
    html += "</body></html>";

    ce::TreeLimits limits;
    limits.max_nodes = 40;
    ce::HtmlDoc document;
    REQUIRE_THROWS_AS(document.parse(html, limits), ce::LimitError);
}

TEST_CASE("XML load rejects excessive nesting") {
    ce::TreeLimits limits;
    limits.max_depth = 10;
    ce::XmlDoc document;
    REQUIRE_THROWS_AS(document.load(nested_xml(20), "deep.xml", limits), ce::LimitError);
}

TEST_CASE("XML load rejects excessive node counts") {
    ce::TreeLimits limits;
    limits.max_nodes = 10;
    ce::XmlDoc document;
    REQUIRE_THROWS_AS(document.load(nested_xml(20), "deep.xml", limits), ce::LimitError);
}

TEST_CASE("descendants_local keeps document order after the iterative rewrite") {
    ce::XmlDoc document;
    document.load("<root><a id='outer'><a id='inner'/></a><a id='last'/></root>", "order.xml");
    const auto found = ce::descendants_local(document.root(), "a");
    REQUIRE(found.size() == 3);
    REQUIRE(std::string(found[0].attribute("id").value()) == "outer");
    REQUIRE(std::string(found[1].attribute("id").value()) == "inner");
    REQUIRE(std::string(found[2].attribute("id").value()) == "last");
}

TEST_CASE("pagebreak unwrapping keeps moved text in document order") {
    ce::HtmlDoc document;
    document.parse(
        "<!doctype html><html><body><p>before<span epub:type=\"pagebreak\">middle</span>after</p></body></html>");
    REQUIRE(document.body().text_content() == "beforemiddleafter");
}

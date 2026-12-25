#include <catch2/catch_test_macros.hpp>

#include <string>

#include "support.hpp"

using ce::test::render_plain;

TEST_CASE("plain headings have no Markdown markers") {
    const std::string text = render_plain("<h1>One</h1><h2>Two</h2>");
    REQUIRE(text.find("One") != std::string::npos);
    REQUIRE(text.find("Two") != std::string::npos);
    REQUIRE(text.find("#") == std::string::npos);
}

TEST_CASE("plain text keeps list markers without emphasis") {
    const std::string text = render_plain("<p>Para <b>bold</b> and <i>italic</i>.</p>"
                                          "<ul><li>alpha</li><li>beta</li></ul>"
                                          "<ol><li>one</li><li>two</li></ol>");
    REQUIRE(text.find("Para bold and italic.") != std::string::npos);
    REQUIRE(text.find("**bold**") == std::string::npos);
    REQUIRE(text.find("*italic*") == std::string::npos);
    REQUIRE(text.find("* alpha") != std::string::npos);
    REQUIRE(text.find("1. one") != std::string::npos);
    REQUIRE(text.find("2. two") != std::string::npos);
}

TEST_CASE("plain blockquotes are indented") {
    const std::string text = render_plain("<blockquote><p>Quoted text.</p></blockquote>");
    REQUIRE(text.find("    Quoted text.") != std::string::npos);
}

TEST_CASE("plain code blocks are indented") {
    const std::string text = render_plain("<pre><code>x = 1\ny = 2</code></pre>");
    REQUIRE(text.find("    x = 1\n    y = 2") != std::string::npos);
}

TEST_CASE("plain tables are flattened to cell text") {
    const std::string text = render_plain("<table><tr><th>A</th><th>B</th></tr>"
                                          "<tr><td>1</td><td>2</td></tr></table>");
    REQUIRE(text.find("AB12") != std::string::npos);
    REQUIRE(text.find("|") == std::string::npos);
}

TEST_CASE("plain links keep their text and drop the URL") {
    const std::string text = render_plain("<p>see <a href='https://example.com/x'>link</a>.</p>");
    REQUIRE(text.find("see link.") != std::string::npos);
    REQUIRE(text.find("example.com") == std::string::npos);
}

TEST_CASE("plain images use alt text only when requested") {
    ce::MarkdownOptions options;
    options.use_alt_text_for_images = true;
    const std::string text = render_plain("<p><img src='pic.png' alt='Picture'/></p>", options);
    REQUIRE(text.find("Picture") != std::string::npos);
}

TEST_CASE("plain thematic breaks and line breaks") {
    const std::string text = render_plain("<p>line<br/>break</p><hr/>");
    REQUIRE(text.find("line\nbreak") != std::string::npos);
    REQUIRE(text.find("---") != std::string::npos);
}

TEST_CASE("plain text omits raw HTML and markup characters") {
    const std::string text = render_plain("<p>H<sub>2</sub>O and <ruby>kan<rt>k</rt></ruby>.</p>");
    REQUIRE(text.find("H2O") != std::string::npos);
    REQUIRE(text.find("<sub>") == std::string::npos);
    REQUIRE(text.find("<ruby>") == std::string::npos);
}

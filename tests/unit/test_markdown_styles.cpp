#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>
#include <vector>

#include "ce/epub.hpp"
#include "ce/log.hpp"
#include "ce/markdown.hpp"
#include "support.hpp"

namespace {

ce::ManifestItem make_css_item(std::string id, std::string href, std::string css) {
    ce::ManifestItem item;
    item.id = std::move(id);
    item.href = std::move(href);
    item.archive_path = item.href;
    item.media_type = "text/css";
    item.data.assign(css.begin(), css.end());
    return item;
}

std::string render_with_stylesheets(const std::string &html, std::vector<ce::ManifestItem> stylesheets) {
    std::vector<ce::ManifestItem> items;
    items.reserve(stylesheets.size() + 1);
    items.push_back(ce::test::make_html_item("ch1", "ch1.xhtml", html));
    for (auto &stylesheet : stylesheets) {
        items.push_back(std::move(stylesheet));
    }
    ce::Book book = ce::test::make_book(std::move(items));
    ce::Log log(0);
    return ce::MarkdownRenderer::render(book, ce::MarkdownOptions{}, log).text;
}

std::string render_with_stylesheet(const std::string &html, const std::string &css) {
    return render_with_stylesheets(html, {make_css_item("style", "style.css", css)});
}

} // namespace

TEST_CASE("linked and inline stylesheets apply in document order") {
    const std::string text =
        render_with_stylesheet("<html><head><style>p { text-transform: uppercase; }</style>"
                               "<link rel='stylesheet' href='style.css'/></head><body><p>hello</p></body></html>",
                               "p { text-transform: none; }");

    REQUIRE(text.find("hello") != std::string::npos);
    REQUIRE(text.find("HELLO") == std::string::npos);
}

TEST_CASE("a media-excluded link does not consume the stylesheet href") {
    const std::string text = render_with_stylesheet(
        "<html><head><link rel='stylesheet' media='print' href='style.css'/>"
        "<link rel='stylesheet' media='screen' href='style.css'/></head><body><p>hello</p></body></html>",
        "p { text-transform: uppercase; }");

    REQUIRE(text.find("HELLO") != std::string::npos);
}

TEST_CASE("local imports load before the importing stylesheet") {
    const std::string text = render_with_stylesheets(
        "<html><head><link rel='stylesheet' href='styles/theme.css'/></head><body><p>hello</p></body></html>",
        {make_css_item("theme", "styles/theme.css", "@import url('base.css'); p { text-transform: none; }"),
         make_css_item("base", "styles/base.css", "p { font-weight: bold; text-transform: uppercase; }")});

    REQUIRE(text.find("**hello**") != std::string::npos);
}

TEST_CASE("imports honour their media query") {
    const std::string text = render_with_stylesheets(
        "<html><head><link rel='stylesheet' href='theme.css'/></head><body><p>hello</p></body></html>",
        {make_css_item("theme", "theme.css", "@import url('print.css') print; p { text-transform: none; }"),
         make_css_item("print", "print.css", "p { font-weight: bold; }")});

    REQUIRE(text.find("hello") != std::string::npos);
    REQUIRE(text.find("**hello**") == std::string::npos);
}

TEST_CASE("cyclic imports terminate and apply once") {
    const std::string text = render_with_stylesheets(
        "<html><head><link rel='stylesheet' href='theme.css'/></head><body><p>hello</p></body></html>",
        {make_css_item("theme", "theme.css", "@import url('base.css'); p { text-transform: none; }"),
         make_css_item("base", "base.css", "@import url('theme.css'); p { font-weight: bold; }")});

    REQUIRE(text.find("**hello**") != std::string::npos);
}

TEST_CASE("a visible child of a hidden element is rendered") {
    const std::string text =
        render_with_stylesheet("<html><body><p style='visibility: hidden'>secret "
                               "<span style='visibility: visible'>shown</span> later</p></body></html>",
                               {});

    REQUIRE(text.find("shown") != std::string::npos);
    REQUIRE(text.find("secret") == std::string::npos);
    REQUIRE(text.find("later") == std::string::npos);
}

TEST_CASE("display none still removes a subtree with visible descendants") {
    const std::string text = render_with_stylesheet("<html><body><p style='display: none'>secret "
                                                    "<span style='visibility: visible'>shown</span></p></body></html>",
                                                    {});

    REQUIRE(text.find("secret") == std::string::npos);
    REQUIRE(text.find("shown") == std::string::npos);
}

TEST_CASE("text-decoration line-through renders as GFM strike-through") {
    const std::string text = ce::test::render_markdown("<p style='text-decoration: line-through'>gone</p>");

    REQUIRE(text.find("~~gone~~") != std::string::npos);
}

TEST_CASE("vertical-align renders superscript and subscript") {
    const std::string text = ce::test::render_markdown(
        "<p><span style='vertical-align: super'>2</span> and <span style='vertical-align: sub'>x</span>"
        " and <sup>3</sup></p>");

    REQUIRE(text.find("<sup>2</sup>") != std::string::npos);
    REQUIRE(text.find("<sub>x</sub>") != std::string::npos);
    REQUIRE(text.find("<sup>3</sup>") != std::string::npos);
}

TEST_CASE("emphasis inside raw inline HTML is preserved") {
    const std::string text = ce::test::render_markdown(
        "<p><sup><b>2</b></sup> and <span style='font-weight: bold; vertical-align: super'>3</span></p>");

    REQUIRE(text.find("<sup>**2**</sup>") != std::string::npos);
    REQUIRE(text.find("<sup>**3**</sup>") != std::string::npos);
}

TEST_CASE("plain text drops superscript and subscript markup") {
    const std::string text =
        ce::test::render_plain("<p><span style='vertical-align: super'>2</span> and <sup>3</sup></p>");

    REQUIRE(text.find("2 and 3") != std::string::npos);
    REQUIRE(text.find("<sup>") == std::string::npos);
}

TEST_CASE("pre-line collapses spaces and preserves newlines") {
    const std::string text = ce::test::render_markdown("<p style='white-space: pre-line'>a   b\nc</p>");

    REQUIRE(text.find("a b  \nc") != std::string::npos);
}

TEST_CASE("list-style none removes the list marker") {
    const std::string text = ce::test::render_markdown("<ul style='list-style: none'><li>alpha</li></ul>");

    REQUIRE(text.find("alpha") != std::string::npos);
    REQUIRE(text.find("- alpha") == std::string::npos);
}

TEST_CASE("font shorthand enables bold and italic rendering") {
    const std::string text = ce::test::render_markdown("<p style='font: italic bold 16px serif'>text</p>");

    REQUIRE(text.find("***text***") != std::string::npos);
}

TEST_CASE("root html styles inherit and can remove the document") {
    const std::string text = render_with_stylesheet("<html><head><link rel='stylesheet' href='style.css'/></head>"
                                                    "<body><p style='font-size: 2em'>large</p></body></html>",
                                                    "html { font-size: 20px; }");

    REQUIRE(text.find("large") != std::string::npos);

    const std::string hidden = render_with_stylesheet(
        "<html><head><link rel='stylesheet' href='style.css'/></head><body><p>gone</p></body></html>",
        "html { display: none; }");
    REQUIRE(hidden.find("gone") == std::string::npos);
}

TEST_CASE("debug style dump lists computed styles") {
    ce::test::TempDir directory;
    ce::MarkdownOptions options;
    options.debug_styles_path = (directory / "styles" / "documents.tsv").string();

    ce::Book book = ce::test::make_book({ce::test::make_html_item(
        "ch1", "ch1.xhtml",
        "<html><body><p id='p1' class='x' style='text-decoration: line-through'>hello</p></body></html>")});
    ce::Log log(0);
    (void)ce::MarkdownRenderer::render(book, options, log);

    const auto bytes = ce::test::read_file(directory / "styles" / "documents.tsv");
    const std::string text(bytes.begin(), bytes.end());
    REQUIRE(text.rfind("document\ttag\tid\tclass\t", 0) == 0);
    REQUIRE(text.find("ch1.xhtml\tp\tp1\tx\tblock\tvisible\t400\tnormal\t16\tnormal\tnone\tdisc\t"
                      "line-through\tbaseline\thello") != std::string::npos);
}

TEST_CASE("capitalize treats apostrophes as word-internal") {
    const std::string text =
        render_with_stylesheet("<html><body><p style='text-transform: capitalize'>don't stop-me don\u2019t</p>"
                               "</body></html>",
                               {});

    REQUIRE(text.find("Don't Stop-Me Don\u2019t") != std::string::npos);
}

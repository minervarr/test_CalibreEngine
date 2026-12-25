#include <catch2/catch_test_macros.hpp>

#include <utility>
#include <vector>

#include "ce/epub.hpp"
#include "ce/markdown.hpp"

namespace {

ce::ManifestItem make_html_item(std::string id, std::string href, std::string html) {
    ce::ManifestItem item;
    item.id = std::move(id);
    item.href = std::move(href);
    item.archive_path = item.href;
    item.media_type = "application/xhtml+xml";
    item.data.assign(html.begin(), html.end());
    return item;
}

ce::Book make_book(std::vector<ce::ManifestItem> items) {
    ce::Book book;
    book.metadata.title = "Test";
    book.metadata.language = "en";
    for (std::size_t i = 0; i < items.size(); ++i) {
        book.spine.push_back(ce::SpineItem{items[i].id, true, i});
    }
    book.manifest = std::move(items);
    return book;
}

std::string render_html(const std::string &html, const ce::MarkdownOptions &options = {}) {
    ce::Book book = make_book({make_html_item("ch1", "ch1.xhtml", html)});
    ce::Log log(0);
    return ce::MarkdownRenderer::render(book, options, log).text;
}

std::string render_plain(const std::string &html, const ce::MarkdownOptions &options = {}) {
    ce::Book book = make_book({make_html_item("ch1", "ch1.xhtml", html)});
    ce::Log log(0);
    return ce::PlainTextRenderer::render(book, options, log).text;
}

} // namespace

TEST_CASE("escapes GFM structural characters") {
    const std::string text = render_html("<p>1. not a list</p><p>2) not a list either</p>"
                                         "<p>a ~~strike~~ b</p><p>= not a heading</p>"
                                         "<p>a | pipe in text</p><p><code>a`b</code></p>"
                                         "<p><code>`x`</code></p>");
    REQUIRE(text.find("1\\. not a list") != std::string::npos);
    REQUIRE(text.find("2\\) not a list either") != std::string::npos);
    REQUIRE(text.find("a \\~~strike\\~~ b") != std::string::npos);
    REQUIRE(text.find("\\= not a heading") != std::string::npos);
    REQUIRE(text.find("a | pipe in text") != std::string::npos);
    REQUIRE(text.find("``a`b``") != std::string::npos);
    REQUIRE(text.find("`` `x` ``") != std::string::npos);
}

TEST_CASE("escapes backticks that start or end a code span") {
    REQUIRE(render_html("<p><code>`leading</code></p>").find("`` `leading ``") != std::string::npos);
    REQUIRE(render_html("<p><code>trailing`</code></p>").find("`` trailing` ``") != std::string::npos);
}

TEST_CASE("preserves MathML and SVG as raw HTML") {
    const std::string text =
        render_html("<p>Inline <math><mi>x</mi><mo>+</mo><mn>1</mn></math>.</p>"
                    "<svg xmlns='http://www.w3.org/2000/svg'><title>Diagram</title>"
                    "<text x='1'>A</text></svg>"
                    "<svg onload='bad()'><script>bad()</script><image href='https://tracker.example/x.png'/>"
                    "<text>kept</text></svg>");
    REQUIRE(text.find("<math><mi>x</mi><mo>+</mo><mn>1</mn></math>") != std::string::npos);
    REQUIRE(text.find("<text x=\"1\">A</text>") != std::string::npos);
    REQUIRE(text.find("onload") == std::string::npos);
    REQUIRE(text.find("bad()") == std::string::npos);
    REQUIRE(text.find("tracker.example") == std::string::npos);
    REQUIRE(text.find("<text>kept</text>") != std::string::npos);

    const std::string plain = render_plain("<p>Inline <math><mi>x</mi><mo>+</mo><mn>1</mn></math>.</p>");
    REQUIRE(plain.find("x+1") != std::string::npos);
    REQUIRE(plain.find("<math>") == std::string::npos);
}

TEST_CASE("renders figures with captions") {
    ce::MarkdownOptions options;
    options.keep_images = true;
    options.image_prefix = "images";
    ce::Book book = make_book({make_html_item(
        "ch1", "ch1.xhtml", "<figure><img src='pic.png' alt='Pic'/><figcaption>A caption</figcaption></figure>")});
    ce::ManifestItem image;
    image.id = "pic";
    image.href = "pic.png";
    image.archive_path = "pic.png";
    image.media_type = "image/png";
    image.data = {1, 2, 3};
    book.manifest.push_back(std::move(image));
    ce::Log log(0);
    const auto rendered = ce::MarkdownRenderer::render(book, options, log);
    REQUIRE(rendered.text.find("![Pic](images/000000.png)") != std::string::npos);
    REQUIRE(rendered.text.find("![Pic](images/000000.png)\n\nA caption") != std::string::npos);
    REQUIRE(rendered.used_images.size() == 1);
}

TEST_CASE("resolves footnotes in separate spine documents") {
    ce::Book book = make_book({
        make_html_item("ch1", "ch1.xhtml", "<p>See <a epub:type='noteref' href='notes.xhtml#fn1'>note</a>.</p>"),
        make_html_item("notes", "notes.xhtml", "<aside epub:type='footnote' id='fn1'><p>Cross note.</p></aside>"),
    });
    ce::Log log(0);
    const auto rendered = ce::MarkdownRenderer::render(book, {}, log);
    REQUIRE(rendered.text.find("See [^1].") != std::string::npos);
    REQUIRE(rendered.text.find("[^1]: Cross note.") != std::string::npos);
    REQUIRE(rendered.text.find("Cross note.") == rendered.text.rfind("Cross note."));
}

TEST_CASE("resolves backwards cross-document footnotes") {
    ce::Book book = make_book({
        make_html_item("notes", "notes.xhtml", "<aside epub:type='footnote' id='fn1'><p>Early note.</p></aside>"),
        make_html_item("ch1", "ch1.xhtml", "<p>See <a epub:type='noteref' href='notes.xhtml#fn1'>note</a>.</p>"),
    });
    ce::Log log(0);
    const auto rendered = ce::MarkdownRenderer::render(book, {}, log);
    REQUIRE(rendered.text.find("See [^1].") != std::string::npos);
    REQUIRE(rendered.text.find("[^1]: Early note.") != std::string::npos);
    REQUIRE(rendered.text.find("Early note.") == rendered.text.rfind("Early note."));
}

TEST_CASE("keeps unreferenced footnote containers as text") {
    const std::string text = render_html("<aside epub:type='footnote' id='fn2'><p>Unused note.</p></aside>");
    REQUIRE(text.find("Unused note.") != std::string::npos);
    REQUIRE(text.find("[^1]") == std::string::npos);
}

TEST_CASE("applies text-transform, list-style-type and white-space") {
    const std::string text =
        render_html("<style>.upper { text-transform: uppercase } .cap { text-transform: capitalize }"
                    "ul.circle { list-style-type: circle } ul.square { list-style-type: square }"
                    "ul.none { list-style-type: none } .pre { white-space: pre-wrap }</style>"
                    "<p class='upper'>Hello there</p><p class='cap'>hello world</p>"
                    "<ul class='circle'><li>circle</li></ul><ul class='square'><li>square</li></ul>"
                    "<ul class='none'><li>plain</li></ul><p><span class='pre'>a  b</span></p>");
    REQUIRE(text.find("HELLO THERE") != std::string::npos);
    REQUIRE(text.find("Hello World") != std::string::npos);
    REQUIRE(text.find("* circle") != std::string::npos);
    REQUIRE(text.find("+ square") != std::string::npos);
    REQUIRE(text.find("plain") != std::string::npos);
    REQUIRE(text.find("- plain") == std::string::npos);
    REQUIRE(text.find("a &nbsp;b") != std::string::npos);
}

TEST_CASE("wraps output at the requested line length") {
    ce::MarkdownOptions options;
    options.max_line_length = 24;
    const std::string text =
        render_html("<p>one two three four five six seven eight nine ten eleven twelve</p>", options);
    std::size_t start = 0;
    while (start < text.size()) {
        const auto end = text.find('\n', start);
        const std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        REQUIRE(line.size() <= 24);
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    REQUIRE(text.find("one two three four five") != std::string::npos);
}

TEST_CASE("honours extra CSS and filter CSS") {
    const std::string html = "<p>hello</p>";
    ce::MarkdownOptions options;
    options.extra_css = "p { text-transform: uppercase }";
    REQUIRE(render_html(html, options).find("HELLO") != std::string::npos);

    ce::MarkdownOptions filtered;
    filtered.filter_css = {"text-transform"};
    REQUIRE(render_html("<style>p { text-transform: uppercase }</style><p>hello</p>", filtered).find("hello") !=
            std::string::npos);
}

TEST_CASE("keeps NBSP and soft hyphen characters") {
    const std::string text = render_html("<p>a&nbsp;b and soft&shy;hyphen</p>");
    REQUIRE(text.find("a\xc2\xa0"
                      "b") != std::string::npos);
    REQUIRE(text.find("soft\xc2\xad"
                      "hyphen") != std::string::npos);
}

TEST_CASE("detects footnote containers by conventional class") {
    const std::string text = render_html("<p>See <a class='noteref' href='#fn1'>1</a>.</p>"
                                         "<div class='footnote' id='fn1'><p>Class note.</p></div>");
    REQUIRE(text.find("See [^1].") != std::string::npos);
    REQUIRE(text.find("[^1]: Class note.") != std::string::npos);
}

TEST_CASE("recovers from malformed XHTML") {
    const std::string text = render_html("<html><body><p>Before <b>bold<p>After</body></html>");
    REQUIRE(text.find("Before") != std::string::npos);
    REQUIRE(text.find("After") != std::string::npos);
}

TEST_CASE("honours display none and visibility hidden") {
    const std::string text = render_html("<style>.gone { display: none } .hidden { visibility: hidden }</style>"
                                         "<p class='gone'>Gone text.</p><p class='hidden'>Hidden text.</p>"
                                         "<p hidden>Attribute hidden.</p><p>Visible text.</p>");
    REQUIRE(text.find("Gone text.") == std::string::npos);
    REQUIRE(text.find("Hidden text.") == std::string::npos);
    REQUIRE(text.find("Attribute hidden.") == std::string::npos);
    REQUIRE(text.find("Visible text.") != std::string::npos);
}

TEST_CASE("ignores page-break CSS and pseudo-element content") {
    const std::string text = render_html("<style>p { page-break-before: always; page-break-after: always } "
                                         "p::before { content: 'PREFIX' } p::after { content: 'SUFFIX' }</style>"
                                         "<p>Body text.</p>");
    REQUIRE(text.find("Body text.") != std::string::npos);
    REQUIRE(text.find("PREFIX") == std::string::npos);
    REQUIRE(text.find("SUFFIX") == std::string::npos);
}

TEST_CASE("formats external links and image alt text") {
    ce::MarkdownOptions options;
    options.keep_links = true;
    const std::string text = render_html("<p><a href='https://example.com/a b(c)'>link</a></p>", options);
    REQUIRE(text.find("[link](<https://example.com/a%20b%28c%29>)") != std::string::npos);

    options.keep_images = true;
    options.image_prefix = "images";
    ce::Book book = make_book({make_html_item("ch1", "ch1.xhtml", "<p><img src='pic.png' alt='a[b]c'/></p>")});
    ce::ManifestItem image;
    image.id = "pic";
    image.href = "pic.png";
    image.archive_path = "pic.png";
    image.media_type = "image/png";
    image.data = {1};
    book.manifest.push_back(std::move(image));
    ce::Log log(0);
    const auto rendered = ce::MarkdownRenderer::render(book, options, log);
    REQUIRE(rendered.text.find("![a\\[b\\]c](images/000000.png)") != std::string::npos);
}

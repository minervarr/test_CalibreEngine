#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "ce/epub.hpp"
#include "ce/markdown.hpp"
#include "support.hpp"

using ce::test::make_book;
using ce::test::make_html_item;
using ce::test::render_markdown;

TEST_CASE("renders heading levels one to six") {
    const std::string text = render_markdown("<h1>One</h1><h2>Two</h2><h3>Three</h3>"
                                             "<h4>Four</h4><h5>Five</h5><h6>Six</h6>");
    REQUIRE(text.find("# One\n") != std::string::npos);
    REQUIRE(text.find("## Two\n") != std::string::npos);
    REQUIRE(text.find("### Three\n") != std::string::npos);
    REQUIRE(text.find("#### Four\n") != std::string::npos);
    REQUIRE(text.find("##### Five\n") != std::string::npos);
    REQUIRE(text.find("###### Six\n") != std::string::npos);
}

TEST_CASE("does not leak emphasis across inline code and images") {
    const std::string text = render_markdown("<p><i>a</i> <code>b</code></p>");
    REQUIRE(text.find("*a* `b`") != std::string::npos);
    REQUIRE(text.find("*a `b`*") == std::string::npos);
}

TEST_CASE("renders nested ordered and unordered lists") {
    const std::string text = render_markdown("<ul><li>alpha</li><li>beta<ul><li>nested</li></ul></li></ul>"
                                             "<ol><li>one</li><li>two</li></ol>");
    REQUIRE(text.find("- alpha\n") != std::string::npos);
    REQUIRE(text.find("- beta\n") != std::string::npos);
    REQUIRE(text.find("    - nested\n") != std::string::npos);
    REQUIRE(text.find("1. one\n") != std::string::npos);
    REQUIRE(text.find("2. two\n") != std::string::npos);
}

TEST_CASE("renders blockquotes") {
    const std::string text = render_markdown("<blockquote><p>Quoted text.</p></blockquote>");
    REQUIRE(text.find("> Quoted text.") != std::string::npos);
}

TEST_CASE("renders fenced code with a language and protects backticks") {
    const std::string text = render_markdown("<pre class='language-python'><code>print(1)</code></pre>"
                                             "<p><code>a`b</code></p>");
    REQUIRE(text.find("```python\nprint(1)\n```") != std::string::npos);
    REQUIRE(text.find("``a`b``") != std::string::npos);
}

TEST_CASE("renders pipe tables and escapes pipes in cells") {
    const std::string text = render_markdown("<table><tr><th>H|1</th><th>H2</th></tr>"
                                             "<tr><td>a|b</td><td>c</td></tr></table>");
    REQUIRE(text.find("| **H\\|1** | **H2** |") != std::string::npos);
    REQUIRE(text.find("| --- | --- |") != std::string::npos);
    REQUIRE(text.find("| a\\|b | c |") != std::string::npos);
}

TEST_CASE("keeps content after self-closing pagebreak spans") {
    const std::string text = render_markdown("<h2><span epub:type='pagebreak' id='p1'/>Heading</h2>"
                                             "<p><span epub:type='pagebreak' id='p2'/>Body text.</p>");
    REQUIRE(text.find("## Heading") != std::string::npos);
    REQUIRE(text.find("Body text.") != std::string::npos);
}

TEST_CASE("does not drop a section after pagebreak-only spans") {
    const std::string text =
        render_markdown("<section><h2><span epub:type='pagebreak'/>Appendix A</h2>"
                        "<span epub:type='pagebreak'/><span epub:type='pagebreak'/>"
                        "<section><table><tr><th>A</th></tr><tr><td>B</td></tr></table></section></section>");
    REQUIRE(text.find("## Appendix A") != std::string::npos);
    REQUIRE(text.find("| **A** |") != std::string::npos);
    REQUIRE(text.find("| B |") != std::string::npos);
}

TEST_CASE("keeps the text of backlink anchors") {
    const std::string text = render_markdown("<p><a href='#ref' epub:type='backlink'>Brinton, D.</a> (1989).</p>");
    REQUIRE(text.find("Brinton, D. (1989).") != std::string::npos);
}

TEST_CASE("emits table captions and leaves headerless first rows as body") {
    const std::string text = render_markdown("<table><caption><b>Excerpt 3</b></caption>"
                                             "<tr><td>1</td><td>J:</td><td>Hello.</td></tr>"
                                             "<tr><td>2</td><td>S:</td><td>Hi.</td></tr></table>");
    REQUIRE(text.find("**Excerpt 3**") != std::string::npos);
    REQUIRE(text.find("|  |  |  |") != std::string::npos);
    REQUIRE(text.find("| 1 | J: | Hello. |") != std::string::npos);
    REQUIRE(text.find("| 2 | S: | Hi. |") != std::string::npos);
}

TEST_CASE("keeps paragraph boundaries inside table cells") {
    const std::string text =
        render_markdown("<table><tr><th>H</th></tr><tr><td><p>One</p><p>Two</p></td></tr></table>");
    REQUIRE(text.find("One<br>Two") != std::string::npos);
}

TEST_CASE("keeps list items on separate lines inside table cells") {
    const std::string text =
        render_markdown("<table><tr><th>H</th></tr><tr><td><ul><li>One</li><li>Two</li></ul></td></tr></table>");
    REQUIRE(text.find("- One<br>- Two") != std::string::npos);
}

TEST_CASE("uses the widest row when emitting a pipe table") {
    const std::string text = render_markdown("<table><tr><th>A</th></tr>"
                                             "<tr><td>x</td><td>y</td></tr></table>");
    REQUIRE(text.find("| x | y |") != std::string::npos);
}

TEST_CASE("falls back to HTML for cells with block code") {
    const std::string text = render_markdown("<table><tr><td><pre>alpha\nbeta</pre></td></tr></table>");
    REQUIRE(text.find("<pre>") != std::string::npos);
}

TEST_CASE("does not merge nested table rows into the outer table") {
    const std::string text = render_markdown("<table><tr><th>Outer</th></tr>"
                                             "<tr><td><table><tr><td>Inner</td></tr></table></td></tr></table>");
    REQUIRE(text.find("<td><table><tbody><tr><td>Inner</td></tr></tbody></table></td>") != std::string::npos);
}

TEST_CASE("renders conversation transcripts as a turn list") {
    const std::string text = render_markdown(
        "<table><caption><b>Excerpt 1</b></caption>"
        "<tr><td>1</td><td>J:</td><td rowspan='2'><p>Hello there, this is a long utterance.</p></td></tr>"
        "<tr><td>2</td><td/></tr>"
        "<tr><td>3</td><td>S:</td><td>Hi.</td></tr></table>");
    REQUIRE(text.find("**Excerpt 1**") != std::string::npos);
    REQUIRE(text.find("- **1\xE2\x80\x93"
                      "2 \xC2\xB7 J:** Hello there, this is a long utterance.") != std::string::npos);
    REQUIRE(text.find("- **3 \xC2\xB7 S:** Hi.") != std::string::npos);
    REQUIRE(text.find("<table>") == std::string::npos);
}

TEST_CASE("transcript rows keep an utterance stored in the speaker column") {
    const std::string text =
        render_markdown("<table><caption>Excerpt 4</caption>"
                        "<tr><td>35</td><td>A:</td><td>Is Japanese difficult? Yes, IT (0.6) IS.</td></tr>"
                        "<tr><td>36</td><td>SS:</td><td>Yes, he is difficult.</td></tr>"
                        "<tr><td>\xE2\x86\x92"
                        "37 A:</td><td>He is \xE2\x80\x93 I am difficult?</td><td/></tr>"
                        "<tr><td>38</td><td></td><td>Yes, he is difficult.=</td></tr></table>");
    REQUIRE(text.find("- **\xE2\x86\x92"
                      "37\xE2\x80\x93"
                      "38 \xC2\xB7 A:** He is \xE2\x80\x93 I am difficult?<br>Yes, he "
                      "is difficult.=") != std::string::npos);
    REQUIRE(text.find("<table>") == std::string::npos);
}

TEST_CASE("renders headerless key/value tables as a list") {
    const std::string text = render_markdown("<table><tr><td>(.)</td><td>Just noticeable pause</td></tr>"
                                             "<tr><td>(words)</td><td>A guess at unclear speech</td></tr></table>");
    REQUIRE(text.find("- **(.)** \xE2\x80\x94 Just noticeable pause") != std::string::npos);
    REQUIRE(text.find("- **(words)** \xE2\x80\x94 A guess at unclear speech") != std::string::npos);
    REQUIRE(text.find("<table>") == std::string::npos);
}

TEST_CASE("combines multi-row table headers into one GFM header") {
    const std::string text =
        render_markdown("<table><thead>"
                        "<tr><th></th><th colspan='2'>School A</th></tr>"
                        "<tr><th></th><th>N</th><th>Mean</th></tr>"
                        "</thead><tbody><tr><td>Attitude</td><td>30</td><td>1.40</td></tr></tbody></table>");
    REQUIRE(text.find("|  | **School A** \xE2\x80\x94 **N** | **School A** \xE2\x80\x94 **Mean** |") !=
            std::string::npos);
    REQUIRE(text.find("| Attitude | 30 | 1.40 |") != std::string::npos);
    REQUIRE(text.find("<table>") == std::string::npos);
}

TEST_CASE("renders matrix tables in long format") {
    const std::string long_text =
        "This descriptor is deliberately long enough to be treated as prose by the classifier.";
    const std::string text =
        render_markdown("<table><thead><tr><th></th><th></th><th>A1</th><th>A2</th><th>B1</th></tr></thead><tbody>"
                        "<tr><td rowspan='2'>Understanding</td><td>Listening</td><td>" +
                        long_text + "</td><td>" + long_text + "</td><td>" + long_text +
                        "</td></tr>"
                        "<tr><td>Reading</td><td>" +
                        long_text + "</td><td>" + long_text + "</td><td>" + long_text + "</td></tr></tbody></table>");
    REQUIRE(text.find("| Area | Skill | Level | Descriptor |") != std::string::npos);
    REQUIRE(text.find("| Understanding | Listening | **A1** |") != std::string::npos);
    REQUIRE(text.find("| Understanding | Reading | **B1** |") != std::string::npos);
    REQUIRE(text.find("<table>") == std::string::npos);
}

TEST_CASE("a single-unit rowspan does not force the HTML fallback") {
    const std::string text = render_markdown("<table><tr><th rowspan='1'>A</th><th>B</th></tr>"
                                             "<tr><td>C</td><td>D</td></tr></table>");
    REQUIRE(text.find("| **A** | **B** |") != std::string::npos);
    REQUIRE(text.find("| C | D |") != std::string::npos);
    REQUIRE(text.find("<table>") == std::string::npos);
}

TEST_CASE("renders thematic breaks, line breaks and strike-through") {
    const std::string text = render_markdown("<p>line<br/>break</p><hr/><p><del>gone</del></p>");
    REQUIRE(text.find("line  \nbreak") != std::string::npos);
    REQUIRE(text.find("* * *") != std::string::npos);
    REQUIRE(text.find("~~gone~~") != std::string::npos);
}

TEST_CASE("escapes image alt text structural characters") {
    ce::MarkdownOptions options;
    options.keep_images = true;
    options.image_prefix = "images";

    ce::ManifestItem image;
    image.id = "pic";
    image.href = "pic.png";
    image.archive_path = "pic.png";
    image.media_type = "image/png";
    image.data = {1, 2, 3};

    ce::Book book = make_book({make_html_item("ch1", "ch1.xhtml", "<p><img src='pic.png' alt='a[b]*c_d\\e'/></p>")});
    book.manifest.push_back(image);

    ce::Log log(0);
    const auto rendered = ce::MarkdownRenderer::render(book, options, log);
    REQUIRE(rendered.text.find("![a\\[b\\]\\*c\\_d\\\\e](images/000000.png)") != std::string::npos);
}

TEST_CASE("numbers footnotes by first reference") {
    const std::string text = render_markdown("<p>Second <a epub:type='noteref' href='#n2'>2</a> then first "
                                             "<a epub:type='noteref' href='#n1'>1</a>.</p>"
                                             "<aside epub:type='footnote' id='n1'><p>First note.</p></aside>"
                                             "<aside epub:type='footnote' id='n2'><p>Second note.</p></aside>");
    REQUIRE(text.find("Second [^1] then first [^2].") != std::string::npos);
    REQUIRE(text.find("[^1]: Second note.") != std::string::npos);
    REQUIRE(text.find("[^2]: First note.") != std::string::npos);
}

TEST_CASE("ends output with a single blank line") {
    const std::string text = render_markdown("<p>Hello</p>");
    REQUIRE(text.size() >= 2);
    REQUIRE(text.substr(text.size() - 2) == "\n\n");
    REQUIRE(text.substr(text.size() - 3) != "\n\n\n");
}

TEST_CASE("collapses spacer paragraphs to one blank line") {
    const std::string text = render_markdown("<h1>Title</h1><p><br/></p><h2>Subtitle</h2><p><br/><br/></p><p>Body</p>");
    REQUIRE(text.find("# Title\n\n## Subtitle\n\nBody") != std::string::npos);
    REQUIRE(text.find("\n\n\n") == std::string::npos);
}

TEST_CASE("drops br-only paragraphs and trims edge breaks") {
    REQUIRE(render_markdown("<p><br/></p>").empty());
    const std::string text = render_markdown("<p><br/>leading<br/>middle<br/></p>");
    REQUIRE(text == "leading  \nmiddle\n\n");
}

TEST_CASE("renders multi-paragraph list items with continuation indentation") {
    const std::string text = render_markdown("<ul><li><p>one</p><p>two</p></li><li>three</li></ul>");
    REQUIRE(text.find("- one\n\n    two\n") != std::string::npos);
    REQUIRE(text.find("- three\n") != std::string::npos);
    REQUIRE(text.find("\n\n\n") == std::string::npos);
}

TEST_CASE("skips empty list items") {
    const std::string text = render_markdown("<ul><li></li><li>text</li></ul>");
    REQUIRE(text.find("- text") != std::string::npos);
    REQUIRE(text.find("- \n") == std::string::npos);
}

TEST_CASE("renders multi-paragraph blockquotes") {
    const std::string text = render_markdown("<blockquote><p>one</p><p>two</p></blockquote>");
    REQUIRE(text.find("> one\n>\n> two") != std::string::npos);
    REQUIRE(text.find(">\n\n") == std::string::npos);
}

TEST_CASE("keeps inline formatting in definition terms") {
    const std::string text = render_markdown("<dl><dt><em>Term</em></dt><dd><strong>Definition</strong></dd></dl>");
    REQUIRE(text.find("*Term*\n: **Definition**") != std::string::npos);
}

TEST_CASE("preserves blank lines inside fenced code") {
    const std::string text = render_markdown("<pre><code>a\n\n\n\nb</code></pre>");
    REQUIRE(text.find("```\na\n\n\n\nb\n```") != std::string::npos);
}

TEST_CASE("does not wrap hard-break lines") {
    ce::MarkdownOptions options;
    options.max_line_length = 8;
    const std::string text = render_markdown("<p>a long line<br/>b</p>", options);
    REQUIRE(text.find("a long line  \nb") != std::string::npos);
}

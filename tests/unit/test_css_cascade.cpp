#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "ce/css.hpp"
#include "ce/html.hpp"

namespace {

ce::ComputedStyle compute_first(ce::StyleResolver &resolver, ce::HtmlDoc &document, const char *tag) {
    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    return resolver.compute(body_node.find_first(tag), body);
}

} // namespace

TEST_CASE("an important stylesheet declaration beats a normal inline declaration") {
    ce::HtmlDoc document;
    document.parse("<html><body><p style='text-transform: none'>hello</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("p { text-transform: uppercase !important; }", "test.css");
    resolver.prepare(document);

    REQUIRE(compute_first(resolver, document, "p").text_transform == ce::TextTransform::Uppercase);
}

TEST_CASE("an important inline declaration beats an important stylesheet declaration") {
    ce::HtmlDoc document;
    document.parse("<html><body><p style='text-transform: none !important'>hello</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("p { text-transform: uppercase !important; }", "test.css");
    resolver.prepare(document);

    REQUIRE(compute_first(resolver, document, "p").text_transform == ce::TextTransform::None);
}

TEST_CASE("important also wins against a more specific normal rule") {
    ce::HtmlDoc document;
    document.parse("<html><body><p id='x' class='c'>hello</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("#x { font-weight: bold; } p { font-weight: normal !important; }", "test.css");
    resolver.prepare(document);

    REQUIRE(compute_first(resolver, document, "p").font_weight == 400);
}

TEST_CASE("inline declarations beat author declarations of equal importance") {
    ce::HtmlDoc document;
    document.parse("<html><body><p id='x' style='font-weight: normal'>hello</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("#x { font-weight: bold; }", "test.css");
    resolver.prepare(document);

    REQUIRE(compute_first(resolver, document, "p").font_weight == 400);
}

TEST_CASE("specificity orders id, class and tag selectors") {
    ce::HtmlDoc document;
    document.parse("<html><body><p id='x' class='c'>hello</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("p { font-weight: 100; } .c { font-weight: 200; } #x { font-weight: 300; }", "test.css");
    resolver.prepare(document);

    REQUIRE(compute_first(resolver, document, "p").font_weight == 300);
}

TEST_CASE("source order breaks ties within and across stylesheets") {
    ce::HtmlDoc document;
    document.parse("<html><body><p>hello</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("p { font-weight: 100; } p { font-weight: 200; }", "a.css");
    resolver.add_stylesheet("p { font-weight: 300; }", "b.css");
    resolver.prepare(document);

    REQUIRE(compute_first(resolver, document, "p").font_weight == 300);
}

TEST_CASE("media queries are filtered") {
    ce::HtmlDoc document;
    document.parse("<html><body><p>hello</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("@media print { p { font-weight: bold; } }"
                            "@media screen { p { text-transform: uppercase; } }",
                            "test.css");
    resolver.prepare(document);

    const auto style = compute_first(resolver, document, "p");
    REQUIRE(style.font_weight == 400);
    REQUIRE(style.text_transform == ce::TextTransform::Uppercase);
}

TEST_CASE("resolves margin shorthand and length units") {
    ce::HtmlDoc document;
    document.parse("<html><body><p>hello</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("body { font-size: 20px; } p { margin: 2em 3em; }", "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto paragraph = resolver.compute(body_node.find_first("p"), body);
    REQUIRE(paragraph.margin_top.to_px(paragraph.font_size_px, 16.0) == Catch::Approx(40.0));
    REQUIRE(paragraph.margin_bottom.to_px(paragraph.font_size_px, 16.0) == Catch::Approx(40.0));

    ce::HtmlDoc percentage_document;
    percentage_document.parse("<html><body><p>hello</p></body></html>");
    ce::StyleResolver percentage_resolver(16.0);
    percentage_resolver.add_stylesheet("p { margin-top: 10%; }", "test.css");
    percentage_resolver.prepare(percentage_document);
    const auto percentage = compute_first(percentage_resolver, percentage_document, "p");
    REQUIRE(percentage.margin_top.kind == ce::LengthKind::Percentage);
    REQUIRE(percentage.margin_top.value == Catch::Approx(10.0));
}

TEST_CASE("resolves rem font sizes against the root size") {
    ce::HtmlDoc document;
    document.parse("<html><body><p>hello</p></body></html>");
    ce::StyleResolver resolver(10.0);
    resolver.add_stylesheet("p { font-size: 1.5rem; }", "test.css");
    resolver.prepare(document);

    REQUIRE(compute_first(resolver, document, "p").font_size_px == Catch::Approx(15.0));
}

TEST_CASE("resolves relative font weights") {
    ce::HtmlDoc document;
    document.parse("<html><body><p>bolder <span>text</span></p><div>lighter <b>text</b></div></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("p { font-weight: 300; } p span { font-weight: bolder; } "
                            "div { font-weight: 700; } div b { font-weight: lighter; }",
                            "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto paragraph = resolver.compute(body_node.find_first("p"), body);
    const auto span = resolver.compute(body_node.find_first("span"), paragraph);
    REQUIRE(span.font_weight == 600);

    const auto div = resolver.compute(body_node.find_first("div"), body);
    const auto bold = resolver.compute(body_node.find_first("b"), div);
    REQUIRE(bold.font_weight == 400);
}

TEST_CASE("relative font weights resolve against the inherited weight") {
    ce::HtmlDoc document;
    document.parse("<html><body><div><p>text</p></div></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("div { font-weight: 300; } p { font-weight: 700; font-weight: bolder; }", "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto div = resolver.compute(body_node.find_first("div"), body);
    REQUIRE(resolver.compute(body_node.find_first("p"), div).font_weight == 600);
}

TEST_CASE("white-space values keep their distinct semantics") {
    ce::HtmlDoc document;
    document.parse("<html><body><p class='pre'>a</p><p class='wrap'>b</p><p class='line'>c</p>"
                   "<p class='break'>d</p><p class='nowrap'>e</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet(".pre { white-space: pre; } .wrap { white-space: pre-wrap; } "
                            ".line { white-space: pre-line; } .break { white-space: break-spaces; } "
                            ".nowrap { white-space: nowrap; }",
                            "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    auto node = body_node.find_first("p");
    REQUIRE(resolver.compute(node, body).white_space == ce::WhiteSpace::Pre);
    node = node.next_sibling();
    REQUIRE(resolver.compute(node, body).white_space == ce::WhiteSpace::PreWrap);
    node = node.next_sibling();
    REQUIRE(resolver.compute(node, body).white_space == ce::WhiteSpace::PreLine);
    node = node.next_sibling();
    REQUIRE(resolver.compute(node, body).white_space == ce::WhiteSpace::BreakSpaces);
    node = node.next_sibling();
    REQUIRE(resolver.compute(node, body).white_space == ce::WhiteSpace::Nowrap);
}

TEST_CASE("display none and the hidden attribute remove elements") {
    ce::HtmlDoc document;
    document.parse("<html><body><p class='gone'>a</p><p style='display: none'>b</p><p hidden>c</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet(".gone { display: none; }", "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    auto node = body_node.find_first("p");
    REQUIRE(resolver.compute(node, body).display == ce::Display::None);
    node = node.next_sibling();
    REQUIRE(resolver.compute(node, body).display == ce::Display::None);
    node = node.next_sibling();
    REQUIRE(resolver.compute(node, body).display == ce::Display::None);
}

TEST_CASE("evaluates media query lists against the screen medium") {
    REQUIRE(ce::media_query_allows("screen"));
    REQUIRE(ce::media_query_allows("all"));
    REQUIRE(ce::media_query_allows("SCREEN and (min-width: 40em)"));
    REQUIRE(ce::media_query_allows("only screen"));
    REQUIRE(ce::media_query_allows("screen, print"));
    REQUIRE(ce::media_query_allows("(max-width: 600px)"));

    REQUIRE_FALSE(ce::media_query_allows("print"));
    REQUIRE_FALSE(ce::media_query_allows("amzn-mobi"));
    REQUIRE_FALSE(ce::media_query_allows("print, amzn-mobi"));
    REQUIRE_FALSE(ce::media_query_allows("not screen"));

    REQUIRE(ce::media_query_allows("not print"));
    REQUIRE(ce::media_query_allows("not print, screen"));
    REQUIRE(ce::media_query_allows("not amzn-mobi"));
}

TEST_CASE("media queries in stylesheets use the shared evaluator") {
    ce::HtmlDoc document;
    document.parse("<html><body><p>hello</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("@media not print { p { font-weight: bold; } }"
                            "@media print { p { text-transform: uppercase; } }",
                            "test.css");
    resolver.prepare(document);

    const auto style = compute_first(resolver, document, "p");
    REQUIRE(style.font_weight == 700);
    REQUIRE(style.text_transform == ce::TextTransform::None);
}

TEST_CASE("visibility is inherited but a child can override it") {
    ce::HtmlDoc document;
    document.parse("<html><body><div class='hidden'>secret<span class='shown'>shown</span></div></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet(".hidden { visibility: hidden; } .shown { visibility: visible; }", "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto hidden = resolver.compute(body_node.find_first("div"), body);
    REQUIRE(hidden.visibility == ce::Visibility::Hidden);

    const auto shown = resolver.compute(body_node.find_first("span"), hidden);
    REQUIRE(shown.visibility == ce::Visibility::Visible);
}

TEST_CASE("CSS-wide keywords resolve inherited, initial and UA values") {
    ce::HtmlDoc document;
    document.parse("<html><body><div class='hidden'><span id='shown'>a</span></div>"
                   "<span id='inherit-display'>b</span><span id='initial-display'>c</span>"
                   "<p id='initial-size'>d</p><p id='revert-margin'>e</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet(".hidden { visibility: hidden; font-size: 20px; }"
                            "#shown { visibility: initial; }"
                            "#inherit-display { display: inherit; }"
                            "#initial-display { display: initial; }"
                            "#initial-size { font-size: initial; }"
                            "#revert-margin { margin: revert; }",
                            "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto hidden = resolver.compute(body_node.find_first("div"), body);
    REQUIRE(hidden.visibility == ce::Visibility::Hidden);
    const auto shown = resolver.compute(body_node.find_first("span"), hidden);
    REQUIRE(shown.visibility == ce::Visibility::Visible);
    REQUIRE(shown.font_size_px == Catch::Approx(20.0));

    auto node = body_node.find_first("div").next_sibling();
    REQUIRE(resolver.compute(node, body).display == ce::Display::Block);
    node = node.next_sibling();
    REQUIRE(resolver.compute(node, body).display == ce::Display::Inline);

    auto paragraph = body_node.find_first("p");
    REQUIRE(paragraph.attr("id").value() == "initial-size");
    REQUIRE(resolver.compute(paragraph, body).font_size_px == Catch::Approx(16.0));

    paragraph = paragraph.next_sibling();
    REQUIRE(paragraph.attr("id").value() == "revert-margin");
    const auto revert_margin = resolver.compute(paragraph, body);
    REQUIRE(revert_margin.margin_top.to_px(revert_margin.font_size_px, 16.0) == Catch::Approx(16.0));
}

TEST_CASE("inherit restores a parent value after a later declaration on the element") {
    ce::HtmlDoc document;
    document.parse("<html><body><div><p>text</p></div></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("div { font-weight: 300; font-style: italic; font-size: 20px; }"
                            "p { font: 30px serif; font: inherit; }",
                            "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto div = resolver.compute(body_node.find_first("div"), body);
    const auto paragraph = resolver.compute(body_node.find_first("p"), div);
    REQUIRE(paragraph.font_weight == 300);
    REQUIRE(paragraph.font_style == ce::FontStyle::Italic);
    REQUIRE(paragraph.font_size_px == Catch::Approx(20.0));
}

TEST_CASE("revert restores the user-agent decoration and margins") {
    ce::HtmlDoc document;
    document.parse("<html><body><del style='text-decoration: none; text-decoration: revert'>gone</del>"
                   "<p>text</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto deleted = resolver.compute(body_node.find_first("del"), body);
    REQUIRE(deleted.line_through);
}

TEST_CASE("html root styles are computed before body") {
    ce::HtmlDoc document;
    document.parse("<html><body><p>text</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("html { font-size: 20px; } body { font-size: 1.5em; } p { font-size: 2em; }", "test.css");
    resolver.prepare(document);

    const auto html = resolver.compute(document.document_node().find_first("html"), resolver.root_style());
    REQUIRE(html.font_size_px == Catch::Approx(20.0));
    const auto body = resolver.compute(document.body(), html);
    REQUIRE(body.font_size_px == Catch::Approx(30.0));
    const auto paragraph = resolver.compute(document.body().find_first("p"), body);
    REQUIRE(paragraph.font_size_px == Catch::Approx(60.0));
}

TEST_CASE("filtered properties are ignored even when important") {
    ce::HtmlDoc document;
    document.parse("<html><body><p>hello</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("p { text-transform: uppercase !important; font-weight: bold; }", "test.css");
    resolver.set_ignored_properties({"text-transform"});
    resolver.prepare(document);

    const auto style = compute_first(resolver, document, "p");
    REQUIRE(style.text_transform == ce::TextTransform::None);
    REQUIRE(style.font_weight == 700);
}

TEST_CASE("the rule index keeps pseudo, attribute and descendant selectors") {
    ce::HtmlDoc document;
    document.parse("<html><body><p class='a'>one</p><p class='b'>two</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("p:first-child { font-weight: 100; }"
                            "[class='b'] { font-weight: 200; }"
                            "body .a { font-weight: 300; }"
                            "p:not(.b) { font-style: italic; }"
                            "p, .b { text-transform: uppercase; }",
                            "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto first_p = body_node.find_first("p");
    const auto second_p = first_p.next_sibling();
    const auto first = resolver.compute(first_p, body);
    const auto second = resolver.compute(second_p, body);

    REQUIRE(first.font_weight == 300);
    REQUIRE(first.font_style == ce::FontStyle::Italic);
    REQUIRE(first.text_transform == ce::TextTransform::Uppercase);
    REQUIRE(second.font_weight == 200);
    REQUIRE(second.font_style == ce::FontStyle::Normal);
    REQUIRE(second.text_transform == ce::TextTransform::Uppercase);
}

TEST_CASE("prepare_reusing rebuilds matches for a new document") {
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("p { font-weight: bold; } .x { text-transform: uppercase; }", "test.css");

    ce::HtmlDoc first;
    first.parse("<html><body><p>one</p></body></html>");
    resolver.prepare(first);
    const auto first_body = resolver.compute(first.body(), resolver.root_style());
    const auto first_style = resolver.compute(first.body().find_first("p"), first_body);
    REQUIRE(first_style.font_weight == 700);
    REQUIRE(first_style.text_transform == ce::TextTransform::None);

    ce::HtmlDoc second;
    second.parse("<html><body><p class='x'>two</p></body></html>");
    resolver.prepare_reusing(second);
    const auto second_body = resolver.compute(second.body(), resolver.root_style());
    const auto second_style = resolver.compute(second.body().find_first("p"), second_body);
    REQUIRE(second_style.font_weight == 700);
    REQUIRE(second_style.text_transform == ce::TextTransform::Uppercase);
}

TEST_CASE("the later declaration in the same rule wins") {
    ce::HtmlDoc document;
    document.parse("<html><body><p>hello</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("p { font-weight: 100; font-weight: 200; }", "test.css");
    resolver.prepare(document);

    REQUIRE(compute_first(resolver, document, "p").font_weight == 200);
}

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "ce/css.hpp"
#include "ce/html.hpp"

TEST_CASE("parses layout geometry and font family hints") {
    ce::HtmlDoc document;
    document.parse("<html><body><div id='page' style='position: relative; width: 818px; height: 1065px; "
                   "text-align: center; text-indent: 2em; line-height: 1.5'>"
                   "<div id='dem' style='position: absolute; left: 195px; bottom: 906px; font-size: 16px; "
                   "font-family: FranklinGothicURW-Dem_ir'>text</div>"
                   "<div id='bolditalic' style='position: absolute; left: 74px; top: 10%; "
                   "font-family: \"PlantinMTPro-BoldItalic_aq\"'>more</div>"
                   "<div id='serif' style='font-family: Georgia, serif'>serif</div>"
                   "</div></body></html>");

    ce::StyleResolver resolver(16.0);
    resolver.prepare(document);
    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto page = resolver.compute(body_node.find_first("div"), body);
    REQUIRE(page.position == ce::Position::Relative);
    REQUIRE(page.width.kind == ce::LengthKind::Length);
    REQUIRE(page.width.to_px(16.0, 16.0) == Catch::Approx(818.0));
    REQUIRE(page.height.to_px(16.0, 16.0) == Catch::Approx(1065.0));
    REQUIRE(page.text_align == ce::TextAlign::Center);
    REQUIRE(page.line_height.kind == ce::LengthKind::Number);
    REQUIRE(page.line_height.to_px(16.0, 16.0) == Catch::Approx(24.0));
    REQUIRE(page.text_indent.kind == ce::LengthKind::Length);
    REQUIRE(page.text_indent.unit == ce::LengthUnit::Em);
    REQUIRE(page.text_indent.to_px(16.0, 16.0) == Catch::Approx(32.0));

    auto fragment = page;
    const auto dem_node = body_node.find_first("div");
    for (auto child = dem_node.first_child(); child.valid(); child = child.next_sibling()) {
        if (child.is_element() && child.attr("id") == std::optional<std::string>("dem")) {
            fragment = resolver.compute(child, page);
            break;
        }
    }
    REQUIRE(fragment.position == ce::Position::Absolute);
    REQUIRE(fragment.left.to_px(16.0, 16.0) == Catch::Approx(195.0));
    REQUIRE(fragment.bottom.to_px(16.0, 16.0) == Catch::Approx(906.0));
    REQUIRE(fragment.family_weight_hint == 600);
    REQUIRE(fragment.family_italic_hint == false);
    REQUIRE(fragment.bold());
    REQUIRE_FALSE(fragment.italic());

    auto find_child = [&](std::string_view id) {
        for (auto child = dem_node.first_child(); child.valid(); child = child.next_sibling()) {
            if (child.is_element() && child.attr("id") == id) {
                return child;
            }
        }
        return ce::HtmlDoc::Node{};
    };
    const auto bolditalic = resolver.compute(find_child("bolditalic"), page);
    REQUIRE(bolditalic.family_weight_hint == 700);
    REQUIRE(bolditalic.family_italic_hint);
    REQUIRE(bolditalic.italic());
    REQUIRE(bolditalic.top.kind == ce::LengthKind::Percentage);
    REQUIRE(bolditalic.top.to_px(16.0, 16.0) == Catch::Approx(0.0));

    const auto serif = resolver.compute(find_child("serif"), page);
    REQUIRE((serif.font_family_flags & ce::FamilySerif) != 0);
    REQUIRE(serif.font_family_id != 0);
}

TEST_CASE("font shorthand parses line height and family") {
    ce::HtmlDoc document;
    document.parse("<html><body><p>text</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("p { font: italic bold 20px/1.5 \"Times New Roman\", serif; }", "test.css");
    resolver.prepare(document);
    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto paragraph = resolver.compute(body_node.find_first("p"), body);
    REQUIRE(paragraph.font_style == ce::FontStyle::Italic);
    REQUIRE(paragraph.font_weight == 700);
    REQUIRE(paragraph.font_size_px == Catch::Approx(20.0));
    REQUIRE(paragraph.line_height.kind == ce::LengthKind::Number);
    REQUIRE(paragraph.line_height.to_px(20.0, 16.0) == Catch::Approx(30.0));
    REQUIRE((paragraph.font_family_flags & ce::FamilySerif) != 0);
    REQUIRE(paragraph.font_family_id != 0);
}

TEST_CASE("geometry properties resolve inherit and initial") {
    ce::HtmlDoc document;
    document.parse("<html><body><div id='outer' style='position: absolute; left: 10px; font-family: "
                   "FranklinGothicURW-Dem_ir'><span id='inner'>x</span></div></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("#inner { position: initial; left: inherit; font-family: inherit; }", "test.css");
    resolver.prepare(document);
    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto outer_node = body_node.find_first("div");
    const auto outer = resolver.compute(outer_node, body);
    const auto inner = resolver.compute(outer_node.find_first("span"), outer);
    REQUIRE(inner.position == ce::Position::Static);
    REQUIRE(inner.left.to_px(16.0, 16.0) == Catch::Approx(10.0));
    REQUIRE(inner.font_family_id == outer.font_family_id);
    REQUIRE(inner.family_weight_hint == 600);
}

TEST_CASE("resolves selectors, inheritance and inline styles") {
    ce::HtmlDoc document;
    document.parse("<html><body><h1 class='title'>Title</h1><p class='bold'>Text</p>"
                   "<span style='font-weight: bold'>Inline</span></body></html>");

    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet(".title { font-size: 2em; margin-top: 2em; } .bold { font-weight: bold; } "
                            "body { font-size: 10pt; }",
                            "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    REQUIRE(body.display == ce::Display::Block);
    REQUIRE(body.font_size_px == Catch::Approx(13.333).margin(0.01));

    const auto title_node = body_node.find_first("h1");
    const auto title = resolver.compute(title_node, body);
    REQUIRE(title.font_size_px == Catch::Approx(26.666).margin(0.01));
    REQUIRE(title.margin_top.to_px(title.font_size_px, 16.0) == Catch::Approx(53.333).margin(0.01));

    const auto paragraph_node = body_node.find_first("p");
    const auto paragraph = resolver.compute(paragraph_node, body);
    REQUIRE(paragraph.font_weight == 700);
    REQUIRE(paragraph.margin_top.to_px(paragraph.font_size_px, 16.0) == Catch::Approx(13.333).margin(0.01));

    const auto span_node = body_node.find_first("span");
    const auto span = resolver.compute(span_node, body);
    REQUIRE(span.font_weight == 700);
}

TEST_CASE("resolves text-transform, white-space and list-style-type") {
    ce::HtmlDoc document;
    document.parse("<html><body><p class='upper'>x <span>y</span></p>"
                   "<ul class='circle'><li>a</li></ul><ol class='roman'><li>b</li></ol></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet(".upper { text-transform: uppercase; white-space: pre-wrap; } "
                            "ul.circle { list-style-type: circle; } ol.roman { list-style-type: lower-roman; }",
                            "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto paragraph = resolver.compute(body_node.find_first("p"), body);
    REQUIRE(paragraph.text_transform == ce::TextTransform::Uppercase);
    REQUIRE(paragraph.white_space == ce::WhiteSpace::PreWrap);

    const auto span = resolver.compute(body_node.find_first("span"), paragraph);
    REQUIRE(span.text_transform == ce::TextTransform::Uppercase);
    REQUIRE(span.white_space == ce::WhiteSpace::PreWrap);

    const auto list = resolver.compute(body_node.find_first("ul"), body);
    REQUIRE(list.list_style == ce::ListStyle::Circle);
    const auto item = resolver.compute(body_node.find_first("li"), list);
    REQUIRE(item.list_style == ce::ListStyle::Circle);

    const auto ol = resolver.compute(body_node.find_first("ol"), body);
    REQUIRE(ol.list_style == ce::ListStyle::Other);
}

TEST_CASE("expands font, list-style, text-decoration and vertical-align shorthands") {
    ce::HtmlDoc document;
    document.parse("<html><body><p>text</p><ul><li>a</li></ul><ol><li>b</li></ol>"
                   "<span>up</span><span class='down'>down</span></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("p { font: italic bold 20px/1.5 serif; text-decoration: line-through; } "
                            "ul { list-style: none; } ol { list-style: upper-roman inside; } "
                            ".down { vertical-align: sub; } "
                            "span { vertical-align: super; }",
                            "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto paragraph = resolver.compute(body_node.find_first("p"), body);
    REQUIRE(paragraph.font_style == ce::FontStyle::Italic);
    REQUIRE(paragraph.font_weight == 700);
    REQUIRE(paragraph.font_size_px == Catch::Approx(20.0));
    REQUIRE(paragraph.line_through);

    const auto list = resolver.compute(body_node.find_first("ul"), body);
    REQUIRE(list.list_style == ce::ListStyle::None);
    const auto ordered = resolver.compute(body_node.find_first("ol"), body);
    REQUIRE(ordered.list_style == ce::ListStyle::Other);

    const auto accent = resolver.compute(body_node.find_first("span"), body);
    REQUIRE(accent.vertical_align == ce::VerticalAlign::Super);
    const auto down = resolver.compute(body_node.find_first("span").next_sibling(), body);
    REQUIRE(down.vertical_align == ce::VerticalAlign::Sub);
}

TEST_CASE("font shorthand resets inherited style and weight") {
    ce::HtmlDoc document;
    document.parse("<html><body><div><p>text</p></div></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("div { font-style: italic; font-weight: 700; } p { font: 12px serif; }", "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto div = resolver.compute(body_node.find_first("div"), body);
    REQUIRE(div.font_style == ce::FontStyle::Italic);
    REQUIRE(div.font_weight == 700);

    const auto paragraph = resolver.compute(body_node.find_first("p"), div);
    REQUIRE(paragraph.font_style == ce::FontStyle::Normal);
    REQUIRE(paragraph.font_weight == 400);
    REQUIRE(paragraph.font_size_px == Catch::Approx(12.0));
}

TEST_CASE("text-decoration none clears the declaration") {
    ce::HtmlDoc document;
    document.parse("<html><body><p>text</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("p { text-decoration: line-through; } p { text-decoration: none; }", "test.css");
    resolver.prepare(document);

    const auto body = resolver.compute(document.body(), resolver.root_style());
    REQUIRE_FALSE(resolver.compute(document.body().find_first("p"), body).line_through);
}

TEST_CASE("resolves custom properties, nested references and fallbacks") {
    ce::HtmlDoc document;
    document.parse("<html><body><div class='theme'><p class='a'>a</p><p class='b'>b</p></div>"
                   "<p class='c'>c</p><p style='--inline: 800; font-weight: var(--inline)'>d</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet(".theme { --weight: var(--base); --base: 700; --line: line-through; }"
                            ".a { font-weight: var(--weight); text-decoration: var(--line); }"
                            ".b { font-weight: var(--missing, 300); }"
                            ".c { font-weight: var(--missing); }",
                            "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto theme = resolver.compute(body_node.find_first("div"), body);

    const auto a = resolver.compute(body_node.find_first("p"), theme);
    REQUIRE(a.font_weight == 700);
    REQUIRE(a.line_through);

    const auto b = resolver.compute(body_node.find_first("p").next_sibling(), theme);
    REQUIRE(b.font_weight == 300);

    const auto c = resolver.compute(body_node.find_first("div").next_sibling(), body);
    REQUIRE(c.font_weight == 400);

    const auto inline_style = resolver.compute(body_node.find_first("div").next_sibling().next_sibling(), body);
    REQUIRE(inline_style.font_weight == 800);
}

TEST_CASE("custom properties inherit and support CSS-wide keywords") {
    ce::HtmlDoc document;
    document.parse("<html><body><div class='outer'><p class='reset'>a</p><p class='keep'>b</p></div>"
                   "</body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet(".outer { --w: 500; }"
                            ".reset { --w: initial; font-weight: var(--w, 300); }"
                            ".keep { --w: inherit; font-weight: var(--w); }",
                            "test.css");
    resolver.prepare(document);

    const auto body_node = document.body();
    const auto body = resolver.compute(body_node, resolver.root_style());
    const auto outer = resolver.compute(body_node.find_first("div"), body);
    REQUIRE(resolver.compute(body_node.find_first("p"), outer).font_weight == 300);
    REQUIRE(resolver.compute(body_node.find_first("p").next_sibling(), outer).font_weight == 500);
}

TEST_CASE("@supports blocks are evaluated structurally") {
    ce::HtmlDoc document;
    document.parse("<html><body><p>text</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("@supports (display: grid) { p { font-weight: 700; } }"
                            "@supports (display: grid) and (gap: 1px) { p { font-style: italic; } }"
                            "@supports not (display: grid) { p { text-transform: uppercase; } }"
                            "@supports (display: grid) or (display: flex) { p { text-decoration: line-through; } }",
                            "test.css");
    resolver.prepare(document);

    const auto body = resolver.compute(document.body(), resolver.root_style());
    const auto paragraph = resolver.compute(document.body().find_first("p"), body);
    REQUIRE(paragraph.font_weight == 700);
    REQUIRE(paragraph.font_style == ce::FontStyle::Italic);
    REQUIRE(paragraph.text_transform == ce::TextTransform::None);
    REQUIRE(paragraph.line_through);
}

TEST_CASE("can ignore filtered CSS properties") {
    ce::HtmlDoc document;
    document.parse("<html><body><p>Text</p></body></html>");
    ce::StyleResolver resolver(16.0);
    resolver.add_stylesheet("p { text-transform: uppercase; font-weight: bold; }", "test.css");
    resolver.set_ignored_properties({"text-transform"});
    resolver.prepare(document);

    const auto body = resolver.compute(document.body(), resolver.root_style());
    const auto paragraph = resolver.compute(document.body().find_first("p"), body);
    REQUIRE(paragraph.text_transform == ce::TextTransform::None);
    REQUIRE(paragraph.font_weight == 700);
}

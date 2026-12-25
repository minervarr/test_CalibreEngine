#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "output/layout.hpp"

#include "ce/markdown.hpp"
#include "support.hpp"

namespace {

ce::layout::Span span(double x, double y, std::string text, double size = 16.0, int weight = 400,
                      std::size_t order = 0) {
    ce::layout::Span value;
    value.x = x;
    value.y = y;
    value.baseline = y;
    value.font_size = size;
    value.weight = weight;
    value.text = std::move(text);
    value.markdown = value.text;
    value.order = order;
    return value;
}

ce::layout::Options options() {
    ce::layout::Options value;
    value.body_font_size = 16.0;
    value.page_width = 800.0;
    value.page_height = 1000.0;
    value.line_height_px = 20.0;
    return value;
}

} // namespace

TEST_CASE("layout merges same-baseline fragments with punctuation") {
    std::vector<ce::layout::Span> spans;
    auto open = span(10.0, 100.0, "(", 16.0);
    auto name = span(18.0, 100.0, "Name", 16.0);
    auto close = span(60.0, 100.0, ")", 16.0);
    auto word1 = span(100.0, 100.0, "Hello", 16.0);
    word1.trailing_space = true;
    auto word2 = span(145.0, 100.0, "world", 16.0);
    spans = {open, name, close, word1, word2};

    const auto lines = ce::layout::build_lines(spans, options());
    REQUIRE(lines.size() == 1);
    REQUIRE(lines[0].text.find("(Name)") != std::string::npos);
    REQUIRE(lines[0].text.find("Hello world") != std::string::npos);
}

TEST_CASE("layout splits paragraphs on a vertical gap") {
    std::vector<ce::layout::Span> spans;
    spans.push_back(span(100.0, 100.0, "one", 16.0, 400, 0));
    spans.push_back(span(100.0, 118.0, "two", 16.0, 400, 1));
    spans.push_back(span(100.0, 150.0, "three", 16.0, 400, 2));

    const auto lines = ce::layout::build_lines(spans, options());
    const auto blocks = ce::layout::build_blocks(lines, ce::layout::ReadingMode::Single, options());
    REQUIRE(blocks.size() == 2);
    REQUIRE(blocks[0].kind == ce::layout::BlockKind::Paragraph);
    REQUIRE(blocks[0].markdown == "one two");
    REQUIRE(blocks[1].markdown == "three");
}

TEST_CASE("layout classifies heading sizes") {
    std::vector<ce::layout::Span> spans;
    spans.push_back(span(100.0, 20.0, "Chapter", 32.0, 800, 0));
    spans.push_back(span(100.0, 120.0, "Section", 20.0, 700, 1));
    spans.push_back(span(100.0, 220.0, "Task", 17.0, 600, 2));
    spans.push_back(span(100.0, 320.0, "Body text that is long enough", 16.0, 400, 3));

    const auto lines = ce::layout::build_lines(spans, options());
    const auto blocks = ce::layout::build_blocks(lines, ce::layout::ReadingMode::Single, options());
    REQUIRE(blocks.size() == 4);
    REQUIRE(blocks[0].kind == ce::layout::BlockKind::Heading);
    REQUIRE(blocks[0].level == 1);
    REQUIRE(blocks[1].level == 2);
    REQUIRE(blocks[2].level == 3);
    REQUIRE(blocks[3].kind == ce::layout::BlockKind::Paragraph);
}

TEST_CASE("layout detects and renders title pages") {
    std::vector<ce::layout::Span> spans;
    spans.push_back(span(100.0, 20.0, "Learning Teaching", 64.0, 800, 0));
    spans.push_back(span(100.0, 140.0, "The Essential Guide", 37.0, 400, 1));
    spans.push_back(span(100.0, 180.0, "to English Teaching", 37.0, 400, 2));
    spans.push_back(span(100.0, 280.0, "Third Edition", 28.0, 400, 3));
    spans.push_back(span(100.0, 340.0, "Jim Scrivener", 31.0, 800, 4));

    const auto lines = ce::layout::build_lines(spans, options());
    REQUIRE(ce::layout::is_title_page(lines, options()));
    const auto blocks = ce::layout::build_title_page(lines, options());
    REQUIRE(blocks.size() == 4);
    REQUIRE(blocks[0].kind == ce::layout::BlockKind::Heading);
    REQUIRE(blocks[0].level == 1);
    REQUIRE(blocks[1].kind == ce::layout::BlockKind::Heading);
    REQUIRE(blocks[1].level == 2);
    REQUIRE(blocks[1].markdown == "The Essential Guide to English Teaching");
    REQUIRE(blocks[2].kind == ce::layout::BlockKind::Paragraph);
    REQUIRE(blocks[3].kind == ce::layout::BlockKind::Paragraph);
}

TEST_CASE("layout detects bullets and hanging indents") {
    std::vector<ce::layout::Span> spans;
    spans.push_back(span(100.0, 100.0, "• First item", 16.0, 400, 0));
    spans.push_back(span(117.0, 118.0, "continued", 16.0, 400, 1));
    spans.push_back(span(100.0, 136.0, "• Second item", 16.0, 400, 2));

    const auto lines = ce::layout::build_lines(spans, options());
    const auto blocks = ce::layout::build_blocks(lines, ce::layout::ReadingMode::Single, options());
    REQUIRE(blocks.size() == 1);
    REQUIRE(blocks[0].kind == ce::layout::BlockKind::ListItem);
    REQUIRE(blocks[0].items.size() == 2);
    REQUIRE(blocks[0].items[0] == "First item continued");
    REQUIRE(blocks[0].items[1] == "Second item");
}

TEST_CASE("layout detects conservative verse") {
    std::vector<ce::layout::Span> spans;
    spans.push_back(span(100.0, 100.0, "line one", 16.0, 400, 0));
    spans.push_back(span(100.0, 118.0, "line two", 16.0, 400, 1));
    spans.push_back(span(100.0, 136.0, "line three", 16.0, 400, 2));
    spans.push_back(span(100.0, 170.0, "line four", 16.0, 400, 3));

    const auto lines = ce::layout::build_lines(spans, options());
    const auto blocks = ce::layout::build_blocks(lines, ce::layout::ReadingMode::Single, options());
    REQUIRE(blocks.size() == 1);
    REQUIRE(blocks[0].kind == ce::layout::BlockKind::Verse);
    REQUIRE(blocks[0].lines.size() == 4);
}

TEST_CASE("layout detects column and row reading order") {
    std::vector<ce::layout::Span> column_spans;
    for (std::size_t column = 0; column < 3; ++column) {
        for (std::size_t row = 0; row < 12; ++row) {
            column_spans.push_back(span(70.0 + 230.0 * static_cast<double>(column),
                                        20.0 + 14.0 * static_cast<double>(row) + 7.0 * static_cast<double>(column),
                                        "entry", 13.0, 400, column * 12 + row));
        }
    }
    const auto columns = ce::layout::detect_reading_order(column_spans, options());
    REQUIRE(columns.mode == ce::layout::ReadingMode::Columns);
    REQUIRE(columns.columns.size() == 3);

    std::vector<ce::layout::Span> row_spans;
    for (std::size_t row = 0; row < 8; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            row_spans.push_back(span(70.0 + 230.0 * static_cast<double>(column), 20.0 + 20.0 * static_cast<double>(row),
                                     "cell", 13.0, 400, row * 3 + column));
        }
    }
    const auto rows = ce::layout::detect_reading_order(row_spans, options());
    REQUIRE(rows.mode == ce::layout::ReadingMode::Rows);
}

TEST_CASE("layout suppresses page numbers and repeated headers") {
    ce::layout::FurnitureState state;
    std::vector<ce::layout::Span> first_page;
    first_page.push_back(span(100.0, 20.0, "Chapter 1", 14.0, 400, 0));
    first_page.push_back(span(100.0, 200.0, "Body text", 16.0, 400, 1));
    first_page.push_back(span(700.0, 970.0, "9", 14.0, 400, 2));
    auto first_lines = ce::layout::build_lines(first_page, options());
    auto first_keep =
        ce::layout::furniture_mask(first_lines, first_page.size(), ce::layout::ReadingMode::Single, options(), state);
    REQUIRE(first_keep[0]);
    REQUIRE(first_keep[1]);
    REQUIRE_FALSE(first_keep[2]);

    std::vector<ce::layout::Span> second_page;
    second_page.push_back(span(100.0, 20.0, "Chapter 1", 14.0, 400, 0));
    second_page.push_back(span(100.0, 200.0, "More text", 16.0, 400, 1));
    auto second_lines = ce::layout::build_lines(second_page, options());
    auto second_keep =
        ce::layout::furniture_mask(second_lines, second_page.size(), ce::layout::ReadingMode::Single, options(), state);
    REQUIRE_FALSE(second_keep[0]);
    REQUIRE(second_keep[1]);
}

TEST_CASE("layout turns aligned toc rows into list entries") {
    std::vector<ce::layout::Span> spans;
    spans.push_back(span(100.0, 100.0, "About the series", 15.0, 400, 0));
    spans.push_back(span(700.0, 100.0, "5", 15.0, 400, 1));
    spans.push_back(span(100.0, 120.0, "About the author", 15.0, 400, 2));
    spans.push_back(span(700.0, 120.0, "6", 15.0, 400, 3));

    const auto lines = ce::layout::build_lines(spans, options());
    const auto blocks = ce::layout::build_blocks(lines, ce::layout::ReadingMode::Rows, options());
    REQUIRE(blocks.size() == 1);
    REQUIRE(blocks[0].kind == ce::layout::BlockKind::ListItem);
    REQUIRE(blocks[0].items.size() == 2);
    REQUIRE(blocks[0].items[0] == "About the series — 5");
    REQUIRE(blocks[0].items[1] == "About the author — 6");
}

TEST_CASE("layout groups aligned rows into a table") {
    std::vector<ce::layout::Span> spans;
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            spans.push_back(span(100.0 + 180.0 * static_cast<double>(column), 100.0 + 20.0 * static_cast<double>(row),
                                 "cell", 13.0, row == 0 ? 700 : 400, row * 3 + column));
        }
    }
    const auto lines = ce::layout::build_lines(spans, options());
    const auto blocks = ce::layout::build_blocks(lines, ce::layout::ReadingMode::Rows, options());
    REQUIRE(blocks.size() == 1);
    REQUIRE(blocks[0].kind == ce::layout::BlockKind::Table);
    REQUIRE(blocks[0].cells.size() == 3);
    REQUIRE(blocks[0].cells[0].size() == 3);
    REQUIRE(blocks[0].header_row);
}

TEST_CASE("index columns keep one entry per line") {
    std::vector<ce::layout::Span> spans;
    for (std::size_t i = 0; i < 8; ++i) {
        spans.push_back(span(80.0, 20.0 + 20.0 * static_cast<double>(i), "alpha, 1", 13.0, 400, i));
        spans.push_back(span(400.0, 30.0 + 20.0 * static_cast<double>(i), "beta, 2", 13.0, 400, 8 + i));
    }
    const auto reading = ce::layout::detect_reading_order(spans, options());
    REQUIRE(reading.mode == ce::layout::ReadingMode::Columns);
    std::vector<ce::layout::Span> left;
    std::vector<ce::layout::Span> right;
    for (const auto &item : spans) {
        (item.x < 200.0 ? left : right).push_back(item);
    }
    const auto left_lines = ce::layout::build_lines(left, options());
    const auto blocks = ce::layout::build_blocks(left_lines, ce::layout::ReadingMode::Columns, options());
    REQUIRE(blocks.size() == 1);
    REQUIRE(blocks[0].kind == ce::layout::BlockKind::Paragraph);
    REQUIRE(blocks[0].markdown.find("  \n") != std::string::npos);
}

TEST_CASE("fixed layout renderer reconstructs a text table") {
    std::string html = "<html><body><div style='position: relative; width: 818px; height: 1000px'>";
    const char *headers[] = {"A", "B", "C"};
    const char *values[] = {"1", "2", "3", "4", "5", "6"};
    for (int column = 0; column < 3; ++column) {
        html += "<div style='position: absolute; left: " + std::to_string(100 + column * 200) +
                "px; bottom: 800px; font-size: 13px; font-weight: 700'>" + headers[column] + "</div>";
    }
    for (int row = 0; row < 2; ++row) {
        for (int column = 0; column < 3; ++column) {
            html += "<div style='position: absolute; left: " + std::to_string(100 + column * 200) +
                    "px; bottom: " + std::to_string(780 - row * 20) + "px; font-size: 13px'>" +
                    values[row * 3 + column] + "</div>";
        }
    }
    html += "</div></body></html>";

    const std::string text = ce::test::render_markdown(html);
    INFO(text);
    REQUIRE(text.find("| A | B | C |") != std::string::npos);
    REQUIRE(text.find("| --- | --- | --- |") != std::string::npos);
    REQUIRE(text.find("| 1 | 2 | 3 |") != std::string::npos);
    REQUIRE(text.find("| 4 | 5 | 6 |") != std::string::npos);
}

TEST_CASE("fixed layout renderer reconstructs positioned fragments") {
    const std::string html =
        "<html><body><div style='position: relative; width: 818px; height: 1065px'>"
        "<div style='position: absolute; left: 195px; bottom: 953px; font-size: 31px; "
        "font-family: FranklinGothicURW-Hea_is'>Chapter 1 Starting out</div>"
        "<div style='position: absolute; left: 195px; bottom: 906px; font-size: 16px'>This chapter offers a general "
        "introduction to ways of working in a language </div>"
        "<div style='position: absolute; left: 195px; bottom: 888px; font-size: 16px'>classroom and to a range of "
        "teacher and learner roles.</div>"
        "<div style='position: absolute; left: 165px; bottom: 826px; font-size: 19px; "
        "font-family: PlantinMTPro-Bold_aq'>1</div>"
        "<div style='position: absolute; left: 195px; bottom: 826px; font-size: 19px; "
        "font-family: PlantinMTPro-Bold_aq'>Classrooms at work</div>"
        "<div style='position: absolute; left: 195px; bottom: 792px; font-size: 17px; "
        "font-family: FranklinGothicURW-Dem_ir'>Task 1.1 Classroom snapshots</div>"
        "<div style='position: absolute; left: 195px; bottom: 700px; font-size: 16px'>• First item</div>"
        "<div style='position: absolute; left: 212px; bottom: 682px; font-size: 16px'>continued</div>"
        "<div style='position: absolute; left: 738px; bottom: 37px; font-size: 14px; "
        "font-family: PlantinMTPro-LightItalic_ji'>9</div>"
        "</div></body></html>";

    const std::string text = ce::test::render_markdown(html);
    REQUIRE(text.find("# Chapter 1 Starting out") != std::string::npos);
    REQUIRE(text.find("## 1 Classrooms at work") != std::string::npos);
    REQUIRE(text.find("### Task 1.1 Classroom snapshots") != std::string::npos);
    REQUIRE(text.find("This chapter offers a general introduction to ways of working in a language classroom and to a "
                      "range of teacher and learner roles.") != std::string::npos);
    REQUIRE(text.find("- First item continued") != std::string::npos);
    REQUIRE(text.find("\n9\n") == std::string::npos);
}

#include <catch2/catch_test_macros.hpp>

#include <string>

#include "output/table.hpp"

using ce::TableKind;
using ce::TableShape;

TEST_CASE("parses HTML span values") {
    REQUIRE(ce::parse_span_value("") == 1);
    REQUIRE(ce::parse_span_value("1") == 1);
    REQUIRE(ce::parse_span_value("2") == 2);
    REQUIRE(ce::parse_span_value(" 3 ") == 3);
    REQUIRE(ce::parse_span_value("0") == 1);
    REQUIRE(ce::parse_span_value("-2") == 1);
    REQUIRE(ce::parse_span_value("abc") == 1);
    REQUIRE(ce::parse_span_value("99999") == 1000);
}

TEST_CASE("parses conversation-analysis line labels") {
    std::string label;
    std::string rest;
    REQUIRE(ce::parse_line_label("12", label, rest));
    REQUIRE(label == "12");
    REQUIRE(rest.empty());

    REQUIRE(ce::parse_line_label("\xE2\x86\x92"
                                 "37 A:",
                                 label, rest));
    REQUIRE(label == "\xE2\x86\x92"
                     "37");
    REQUIRE(rest == "A:");

    REQUIRE_FALSE(ce::parse_line_label("Line 12", label, rest));
    REQUIRE_FALSE(ce::parse_line_label("", label, rest));
}

TEST_CASE("formats transcript line ranges") {
    REQUIRE(ce::format_line_range("1", "4") == "1\xE2\x80\x93"
                                               "4");
    REQUIRE(ce::format_line_range("4", "4") == "4");
    REQUIRE(ce::format_line_range("\xE2\x86\x92"
                                  "21",
                                  "22") == "\xE2\x86\x92"
                                           "21\xE2\x80\x93"
                                           "22");
    REQUIRE(ce::format_line_range("1", "") == "1");
    REQUIRE(ce::format_line_range("A", "B") == "A\xE2\x80\x93"
                                               "B");
}

TEST_CASE("expands row and column spans into a grid") {
    TableShape table;
    table.rows.resize(2);
    table.rows[0].cells.push_back(ce::TableCellShape{1, 2, true, false, 1, "A"});
    table.rows[0].cells.push_back(ce::TableCellShape{2, 1, true, false, 1, "B"});
    table.rows[1].cells.push_back(ce::TableCellShape{1, 1, false, false, 1, "C"});

    const auto grid = ce::build_table_grid(table);
    REQUIRE(grid.columns == 3);
    REQUIRE(grid.slots[0][0].valid);
    REQUIRE(grid.slots[0][0].cell == 0);
    REQUIRE(grid.origin[0][0]);
    REQUIRE(grid.slots[0][1].valid);
    REQUIRE(grid.slots[0][1].cell == 1);
    REQUIRE(grid.origin[0][1]);
    REQUIRE(grid.slots[0][2].cell == 1);
    REQUIRE_FALSE(grid.origin[0][2]);
    REQUIRE(grid.slots[1][0].cell == 0);
    REQUIRE_FALSE(grid.origin[1][0]);
    REQUIRE(grid.slots[1][1].cell == 0);
    REQUIRE(grid.origin[1][1]);
}

TEST_CASE("classifies transcripts, key/value tables and matrices") {
    TableShape transcript;
    transcript.caption = "Excerpt 1";
    transcript.rows.resize(2);
    transcript.rows[0].cells.push_back(ce::TableCellShape{1, 1, false, false, 1, "1"});
    transcript.rows[0].cells.push_back(ce::TableCellShape{1, 1, false, false, 2, "J:"});
    transcript.rows[0].cells.push_back(
        ce::TableCellShape{1, 1, false, false, 32, "A long utterance for classification."});
    transcript.rows[1].cells.push_back(ce::TableCellShape{1, 1, false, false, 1, "2"});
    transcript.rows[1].cells.push_back(ce::TableCellShape{1, 1, false, false, 2, "S:"});
    transcript.rows[1].cells.push_back(ce::TableCellShape{1, 1, false, false, 32, "Another long utterance."});
    REQUIRE(ce::classify_table(transcript) == TableKind::Transcript);

    TableShape glossary;
    glossary.rows.resize(2);
    glossary.rows[0].cells.push_back(ce::TableCellShape{1, 1, false, false, 3, "(.)"});
    glossary.rows[0].cells.push_back(ce::TableCellShape{1, 1, false, false, 20, "Just noticeable pause"});
    glossary.rows[1].cells.push_back(ce::TableCellShape{1, 1, false, false, 5, "wo:rd"});
    glossary.rows[1].cells.push_back(ce::TableCellShape{1, 1, false, false, 40, "A stretched preceding sound"});
    REQUIRE(ce::classify_table(glossary) == TableKind::KeyValue);

    TableShape matrix;
    matrix.header_row_count = 1;
    matrix.rows.resize(3);
    matrix.rows[0].cells.push_back(ce::TableCellShape{1, 1, true, false, 0, ""});
    matrix.rows[0].cells.push_back(ce::TableCellShape{1, 1, true, false, 0, ""});
    matrix.rows[0].cells.push_back(ce::TableCellShape{1, 1, true, false, 2, "A1"});
    matrix.rows[0].cells.push_back(ce::TableCellShape{1, 1, true, false, 2, "A2"});
    matrix.rows[0].cells.push_back(ce::TableCellShape{1, 1, true, false, 2, "B1"});
    matrix.rows[1].cells.push_back(ce::TableCellShape{1, 2, false, false, 10, "Understanding"});
    matrix.rows[1].cells.push_back(ce::TableCellShape{1, 1, false, false, 8, "Listening"});
    for (int i = 0; i < 3; ++i) {
        matrix.rows[1].cells.push_back(ce::TableCellShape{1, 1, false, false, 90, "Long descriptor text"});
    }
    matrix.rows[2].cells.push_back(ce::TableCellShape{1, 1, false, false, 8, "Reading"});
    for (int i = 0; i < 3; ++i) {
        matrix.rows[2].cells.push_back(ce::TableCellShape{1, 1, false, false, 90, "Long descriptor text"});
    }
    REQUIRE(ce::classify_table(matrix) == TableKind::Matrix);
}

TEST_CASE("block content still selects the HTML fallback") {
    TableShape table;
    table.rows.resize(1);
    table.rows[0].cells.push_back(ce::TableCellShape{1, 1, false, true, 10, "<pre>code</pre>"});
    REQUIRE(ce::classify_table(table) == TableKind::Complex);
}

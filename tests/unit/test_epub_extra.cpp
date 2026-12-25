#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "ce/epub.hpp"
#include "ce/log.hpp"
#include "ce/markdown.hpp"
#include "ce/zip.hpp"
#include "support.hpp"

namespace {

std::string package(std::string_view metadata, std::string_view manifest, std::string_view spine,
                    std::string_view extra = {}) {
    return "<?xml version='1.0' encoding='utf-8'?><package xmlns='http://www.idpf.org/2007/opf' version='3.0' "
           "unique-identifier='pub-id'>" +
           std::string(metadata) + std::string(manifest) + std::string(spine) + std::string(extra) + "</package>";
}

void write_epub(const std::filesystem::path &path, const std::string &opf,
                const std::vector<std::pair<std::string, std::string>> &files) {
    ce::ZipWriter zip;
    zip.open(path.string());
    zip.add("mimetype", "application/epub+zip");
    zip.add("META-INF/container.xml", ce::test::container_xml("OEBPS/content.opf"));
    zip.add("OEBPS/content.opf", opf);
    for (const auto &[name, data] : files) {
        zip.add("OEBPS/" + name, data);
    }
    zip.close();
}

} // namespace

TEST_CASE("reads the EPUB3 fixed-layout rendition metadata") {
    ce::test::TempDir dir;
    const auto path = dir / "fixed.epub";
    const std::string opf =
        package("<metadata xmlns:dc='http://purl.org/dc/elements/1.1/'><dc:title>Fixed</dc:title>"
                "<dc:language>en</dc:language><dc:identifier id='pub-id'>fixed-id</dc:identifier>"
                "<meta property='rendition:layout'>pre-paginated</meta></metadata>",
                "<manifest><item id='ch1' href='ch1.xhtml' media-type='application/xhtml+xml'/></manifest>",
                "<spine><itemref idref='ch1'/></spine>");
    write_epub(path, opf, {{"ch1.xhtml", "<html><body><p>Text.</p></body></html>"}});

    ce::Log log(0);
    const ce::Book book = ce::EpubReader::read(path.string(), log);
    REQUIRE(book.metadata.pre_paginated);
}

TEST_CASE("reads EPUB3 navigation documents with nested entries") {
    ce::test::TempDir dir;
    const auto path = dir / "nav.epub";

    const std::string opf =
        package("<metadata xmlns:dc='http://purl.org/dc/elements/1.1/'><dc:title>Nav</dc:title>"
                "<dc:language>en</dc:language><dc:identifier id='pub-id'>nav-id</dc:identifier></metadata>",
                "<manifest><item id='nav' href='nav.xhtml' media-type='application/xhtml+xml' properties='nav'/>"
                "<item id='ch1' href='ch1.xhtml' media-type='application/xhtml+xml'/></manifest>",
                "<spine><itemref idref='ch1'/></spine>");

    write_epub(path, opf,
               {{"nav.xhtml", "<html><body><nav epub:type='toc'><ol><li><a href='ch1.xhtml'>Chapter</a>"
                              "<ol><li><a href='ch1.xhtml#s1'>Section</a></li></ol></li></ol></nav></body></html>"},
                {"ch1.xhtml", "<html><body><h1 id='s1'>Chapter</h1><p>Text.</p></body></html>"}});

    ce::Log log(0);
    const ce::Book book = ce::EpubReader::read(path.string(), log);
    REQUIRE(book.toc.size() == 1);
    REQUIRE(book.toc[0].title == "Chapter");
    REQUIRE(book.toc[0].children.size() == 1);
    REQUIRE(book.toc[0].children[0].title == "Section");
    REQUIRE(book.toc[0].children[0].href == "ch1.xhtml#s1");
}

TEST_CASE("finds a cover declared with the EPUB3 cover-image property") {
    ce::test::TempDir dir;
    const auto path = dir / "cover.epub";

    const std::string opf =
        package("<metadata xmlns:dc='http://purl.org/dc/elements/1.1/'><dc:title>Cover</dc:title>"
                "<dc:language>en</dc:language><dc:identifier id='pub-id'>cover-id</dc:identifier></metadata>",
                "<manifest><item id='ch1' href='ch1.xhtml' media-type='application/xhtml+xml'/>"
                "<item id='cover' href='cover.jpg' media-type='image/jpeg' properties='cover-image'/></manifest>",
                "<spine><itemref idref='ch1'/></spine>");

    write_epub(path, opf, {{"ch1.xhtml", "<html><body><p>Text.</p></body></html>"}, {"cover.jpg", "\xff\xd8\xff\xd9"}});

    ce::Log log(0);
    const ce::Book book = ce::EpubReader::read(path.string(), log);
    REQUIRE(book.cover_href() == "cover.jpg");
}

TEST_CASE("selects the unique identifier and reads extended metadata") {
    ce::test::TempDir dir;
    const auto path = dir / "metadata.epub";

    const std::string opf =
        package("<metadata xmlns:dc='http://purl.org/dc/elements/1.1/' xmlns:opf='http://www.idpf.org/2007/opf'>"
                "<dc:title file-as='Sort, Title'>Title</dc:title><dc:language>en</dc:language>"
                "<dc:creator opf:file-as='One, A' opf:role='aut'>A One</dc:creator>"
                "<dc:creator opf:file-as='Two, B' opf:role='edt'>B Two</dc:creator>"
                "<dc:identifier id='isbn'>isbn-value</dc:identifier>"
                "<dc:identifier id='pub-id' opf:scheme='UUID'>urn:uuid:primary-value</dc:identifier>"
                "<dc:subject>One</dc:subject><dc:subject>Two</dc:subject>"
                "<meta property='belongs-to-collection' id='series'>Series Name</meta>"
                "<meta refines='#series' property='group-position'>3</meta>"
                "<meta property='calibre:title_sort'>Sort, Title</meta></metadata>",
                "<manifest><item id='ch1' href='ch1.xhtml' media-type='application/xhtml+xml'/></manifest>",
                "<spine><itemref idref='ch1'/></spine>");

    write_epub(path, opf, {{"ch1.xhtml", "<html><body><p>Text.</p></body></html>"}});

    ce::Log log(0);
    const ce::Book book = ce::EpubReader::read(path.string(), log);
    REQUIRE(book.metadata.title == "Title");
    REQUIRE(book.metadata.title_sort == "Sort, Title");
    REQUIRE(book.metadata.unique_identifier == "pub-id");
    REQUIRE(book.metadata.identifiers.size() == 2);
    REQUIRE(book.metadata.identifiers[1].id == "pub-id");
    REQUIRE(book.metadata.identifiers[1].scheme == "uuid");
    REQUIRE(book.metadata.identifiers[1].value == "primary-value");
    REQUIRE(book.metadata.authors.size() == 2);
    REQUIRE(book.metadata.authors[1].role == "edt");
    REQUIRE(book.metadata.subjects == std::vector<std::string>{"One", "Two"});
    REQUIRE(book.metadata.series == "Series Name");
    REQUIRE(book.metadata.series_index.has_value());
    REQUIRE(*book.metadata.series_index == 3.0);
}

TEST_CASE("skips a manifest resource that is missing from the archive") {
    ce::test::TempDir dir;
    const auto path = dir / "missing.epub";

    const std::string opf =
        package("<metadata xmlns:dc='http://purl.org/dc/elements/1.1/'><dc:title>Missing</dc:title>"
                "<dc:language>en</dc:language><dc:identifier id='pub-id'>missing-id</dc:identifier></metadata>",
                "<manifest><item id='ch1' href='ch1.xhtml' media-type='application/xhtml+xml'/>"
                "<item id='gone' href='gone.css' media-type='text/css'/></manifest>",
                "<spine><itemref idref='ch1'/></spine>");

    write_epub(path, opf, {{"ch1.xhtml", "<html><body><p>Still here.</p></body></html>"}});

    ce::Log log(0);
    const ce::Book book = ce::EpubReader::read(path.string(), log);
    REQUIRE(book.manifest.size() == 2);
    REQUIRE(book.manifest[1].data.empty());
    const auto rendered = ce::MarkdownRenderer::render(book, {}, log);
    REQUIRE(rendered.text.find("Still here.") != std::string::npos);
}

TEST_CASE("normalizes percent-encoded and escaping manifest hrefs") {
    ce::test::TempDir dir;
    const auto path = dir / "paths.epub";

    const std::string opf =
        package("<metadata xmlns:dc='http://purl.org/dc/elements/1.1/'><dc:title>Paths</dc:title>"
                "<dc:language>en</dc:language><dc:identifier id='pub-id'>paths-id</dc:identifier></metadata>",
                "<manifest><item id='ch1' href='ch%201.xhtml' media-type='application/xhtml+xml'/>"
                "<item id='up' href='../../outside.xhtml' media-type='application/xhtml+xml'/></manifest>",
                "<spine><itemref idref='ch1'/></spine>");

    write_epub(path, opf, {{"ch 1.xhtml", "<html><body><p>Spaced name.</p></body></html>"}});

    ce::Log log(0);
    const ce::Book book = ce::EpubReader::read(path.string(), log);
    REQUIRE(book.manifest[0].href == "ch 1.xhtml");
    REQUIRE(book.manifest[0].archive_path == "OEBPS/ch 1.xhtml");
    // Path normalization must never leave an archive path that escapes upwards.
    for (const auto &item : book.manifest) {
        REQUIRE(item.archive_path.find("..") == std::string::npos);
    }
    const auto rendered = ce::MarkdownRenderer::render(book, {}, log);
    REQUIRE(rendered.text.find("Spaced name.") != std::string::npos);
}

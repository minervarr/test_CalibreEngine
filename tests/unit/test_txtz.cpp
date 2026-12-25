#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "ce/crc32.hpp"
#include "ce/error.hpp"
#include "ce/txtz.hpp"
#include "ce/zip.hpp"
#include "support.hpp"

namespace {

std::string as_text(const std::vector<std::uint8_t> &bytes) {
    return std::string(bytes.begin(), bytes.end());
}

ce::Book make_metadata_book() {
    ce::Book book;
    book.metadata.title = "A <Title> & More";
    book.metadata.title_sort = "Title, A";
    book.metadata.language = "en";
    book.metadata.publisher = "Publisher";
    book.metadata.pubdate = "2024-01-02";
    book.metadata.description = "Description with \"quotes\" and 'apostrophes'.";
    book.metadata.series = "Series & Co";
    book.metadata.series_index = 1.5;
    book.metadata.subjects = {"One", "Two"};

    ce::Identifier first;
    first.id = "other-id";
    first.scheme = "isbn";
    first.value = "9780000000000";
    ce::Identifier primary;
    primary.id = "BookID";
    primary.scheme = "uuid";
    primary.value = "11111111-2222-3333-4444-555555555555";
    book.metadata.identifiers = {first, primary};
    book.metadata.unique_identifier = "BookID";

    ce::Author author;
    author.name = "Jane Doe";
    author.file_as = "Doe, Jane";
    author.role = "aut";
    book.metadata.authors.push_back(author);
    return book;
}

ce::ManifestItem make_image(std::vector<std::uint8_t> bytes) {
    ce::ManifestItem item;
    item.id = "img";
    item.href = "images/pic.png";
    item.archive_path = "images/pic.png";
    item.media_type = "image/png";
    item.data = std::move(bytes);
    return item;
}

} // namespace

TEST_CASE("write_text_file writes UTF-8 with the requested newlines") {
    ce::test::TempDir dir;

    const auto unix_path = dir / "unix.txt";
    ce::write_text_file(unix_path.string(), "a\nb\n", "utf-8", "unix");
    REQUIRE(as_text(ce::test::read_file(unix_path)) == "a\nb\n");

    const auto windows_path = dir / "windows.txt";
    ce::write_text_file(windows_path.string(), "a\nb\n", "utf-8", "windows");
    REQUIRE(as_text(ce::test::read_file(windows_path)) == "a\r\nb\r\n");

    const auto mac_path = dir / "mac.txt";
    ce::write_text_file(mac_path.string(), "a\nb\n", "utf-8", "old_mac");
    REQUIRE(as_text(ce::test::read_file(mac_path)) == "a\rb\r");
}

TEST_CASE("write_text_file creates parent directories") {
    ce::test::TempDir dir;
    const auto path = dir / "nested" / "deeper" / "out.txt";
    ce::write_text_file(path.string(), "text", "utf-8", "unix");
    REQUIRE(as_text(ce::test::read_file(path)) == "text");
}

TEST_CASE("write_text_file rejects an unsupported encoding") {
    ce::test::TempDir dir;
    const auto path = dir / "out.txt";
    REQUIRE_THROWS_AS(ce::write_text_file(path.string(), "text", "latin-1", "unix"), ce::Error);
}

TEST_CASE("write_txtz writes text, directories, images and metadata") {
    ce::test::TempDir dir;
    const auto path = dir / "out.txtz";

    ce::ManifestItem image = make_image({0x89, 'P', 'N', 'G'});
    std::vector<ce::OutputImage> images{{image.href, "images/000000.png", &image}};

    ce::TxtzOptions options;
    options.text_name = "book.txt";
    options.newline = "windows";
    options.deterministic = true;

    ce::write_txtz(path.string(), "line one\nline two\n", images, "<metadata/>", options);

    ce::ZipReader zip;
    zip.open(path.string());
    REQUIRE(zip.has("book.txt"));
    REQUIRE(zip.has("metadata.opf"));
    REQUIRE(zip.has("images/000000.png"));
    REQUIRE(as_text(zip.read("book.txt")) == "line one\r\nline two\r\n");
    REQUIRE(as_text(zip.read("metadata.opf")) == "<metadata/>");
    REQUIRE(zip.read("images/000000.png") == image.data);

    bool has_directory = false;
    for (const auto &entry : zip.entries()) {
        if (entry == "images/") {
            has_directory = true;
        }
    }
    REQUIRE(has_directory);
}

TEST_CASE("write_txtz copies compressed payloads without recompressing") {
    ce::test::TempDir dir;
    const auto path = dir / "out.txtz";

    // Stored payload: compressed_data is the byte stream and method 0.
    ce::ManifestItem image;
    image.id = "img";
    image.href = "images/stored.png";
    image.media_type = "image/png";
    image.compressed_data = {1, 2, 3, 4};
    image.compression_method = 0;
    image.crc32_value = ce::crc32(0, image.compressed_data.data(), image.compressed_data.size());
    image.uncompressed_size = image.compressed_data.size();
    std::vector<ce::OutputImage> images{{image.href, "images/000000.png", &image}};

    ce::write_txtz(path.string(), "text", images, "<metadata/>", {});

    ce::ZipReader zip;
    zip.open(path.string());
    ce::ZipEntryInfo info;
    const auto raw = zip.read_compressed("images/000000.png", info);
    REQUIRE(info.method == 0);
    REQUIRE(raw == image.compressed_data);
    REQUIRE(zip.read("images/000000.png") == image.compressed_data);
}

TEST_CASE("write_txtz rejects a missing image payload and unsupported encoding") {
    ce::test::TempDir dir;
    const auto path = dir / "out.txtz";

    std::vector<ce::OutputImage> images{{"images/pic.png", "images/000000.png", nullptr}};
    REQUIRE_THROWS_AS(ce::write_txtz(path.string(), "text", images, "<metadata/>", {}), ce::Error);

    ce::TxtzOptions options;
    options.encoding = "latin-1";
    REQUIRE_THROWS_AS(ce::write_txtz(path.string(), "text", {}, "<metadata/>", options), ce::Error);
}

TEST_CASE("write_markdown_bundle writes sidecar images") {
    ce::test::TempDir dir;
    const auto path = dir / "book.md";

    ce::ManifestItem image = make_image({9, 8, 7});
    std::vector<ce::OutputImage> images{{image.href, "book_images/000000.png", &image}};

    ce::write_markdown_bundle(path.string(), "![x](book_images/000000.png)\n", images, "book_images", "unix");

    REQUIRE(as_text(ce::test::read_file(path)) == "![x](book_images/000000.png)\n");
    REQUIRE(ce::test::read_file(dir / "book_images" / "000000.png") == image.data);
}

TEST_CASE("build_metadata_opf emits the primary identifier and ordered fields") {
    const ce::Book book = make_metadata_book();
    const std::string text =
        ce::build_metadata_opf(book, "markdown", "images/000000.png");

    REQUIRE(text.find("<dc:Language>en</dc:Language>") != std::string::npos);
    REQUIRE(text.find("<dc:Title>A &lt;Title&gt; &amp; More</dc:Title>") != std::string::npos);
    REQUIRE(text.find("<dc:TitleSort>Title, A</dc:TitleSort>") != std::string::npos);
    REQUIRE(text.find("<dc:Creator file-as=\"Doe, Jane\" role=\"aut\">Jane Doe</dc:Creator>") != std::string::npos);
    REQUIRE(text.find("<dc:Identifier id=\"BookID\" scheme=\"uuid\">"
                      "11111111-2222-3333-4444-555555555555</dc:Identifier>") != std::string::npos);
    REQUIRE(text.find("9780000000000") == std::string::npos);
    REQUIRE(text.find("<dc:Publisher>Publisher</dc:Publisher>") != std::string::npos);
    REQUIRE(text.find("<dc:Date>2024-01-02</dc:Date>") != std::string::npos);
    REQUIRE(text.find("<dc:Description>Description with &quot;quotes&quot; and &apos;apostrophes&apos;."
                      "</dc:Description>") != std::string::npos);
    REQUIRE(text.find("<dc:Subject>One</dc:Subject>") != std::string::npos);
    REQUIRE(text.find("<dc:Subject>Two</dc:Subject>") != std::string::npos);
    REQUIRE(text.find("<dc:Contributor role=\"bkp\">calibreEngine ") != std::string::npos);
    REQUIRE(text.find("<meta name=\"calibre:series\" content=\"Series &amp; Co\"/>") != std::string::npos);
    REQUIRE(text.find("<meta name=\"calibre:series_index\" content=\"1.5\"/>") != std::string::npos);
    REQUIRE(text.find("<meta name=\"cover\" content=\"cover\"/>") != std::string::npos);
    REQUIRE(text.find("<text-formatting>markdown</text-formatting>") != std::string::npos);
    REQUIRE(text.find("<cover-relpath-from-base>images/000000.png</cover-relpath-from-base>") != std::string::npos);
}

TEST_CASE("build_metadata_opf falls back to the first UUID identifier") {
    ce::Book book;
    book.metadata.title = "T";
    book.metadata.language = "en";
    ce::Identifier isbn;
    isbn.scheme = "isbn";
    isbn.value = "123";
    ce::Identifier uuid;
    uuid.scheme = "uuid";
    uuid.value = "uuid-value";
    book.metadata.identifiers = {isbn, uuid};

    const std::string text = ce::build_metadata_opf(book, "plain", {});
    REQUIRE(text.find("<dc:Identifier scheme=\"uuid\">uuid-value</dc:Identifier>") != std::string::npos);
    REQUIRE(text.find("name=\"cover\"") == std::string::npos);
    REQUIRE(text.find("<x-metadata>") == std::string::npos);
    REQUIRE(text.find("<cover-relpath-from-base>") == std::string::npos);
}

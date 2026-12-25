#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ce/crc32.hpp"
#include "ce/epub.hpp"
#include "ce/error.hpp"
#include "ce/markdown.hpp"
#include "ce/zip.hpp"

namespace {

std::string temp_epub_path() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return (std::filesystem::temp_directory_path() / ("ce_epub_test_" + std::to_string(stamp) + ".epub")).string();
}

void add_text(ce::ZipWriter &zip, const std::string &name, const std::string &data) {
    zip.add(name, data);
}

std::string make_epub(const std::string &path) {
    ce::ZipWriter zip;
    zip.open(path);
    add_text(zip, "META-INF/container.xml",
             "<?xml version='1.0'?><container xmlns='urn:oasis:names:tc:opendocument:xmlns:container' "
             "version='1.0'><rootfiles><rootfile full-path='OEBPS/content.opf' "
             "media-type='application/oebps-package+xml'/></rootfiles></container>");
    add_text(zip, "OEBPS/content.opf",
             "<?xml version='1.0' encoding='utf-8'?>"
             "<package xmlns='http://www.idpf.org/2007/opf' version='2.0' unique-identifier='id'>"
             "<metadata xmlns:dc='http://purl.org/dc/elements/1.1/' xmlns:opf='http://www.idpf.org/2007/opf'>"
             "<dc:title>Test Book</dc:title><dc:creator opf:file-as='Author, Test'>Test Author</dc:creator>"
             "<dc:language>en</dc:language><dc:identifier id='id' opf:scheme='uuid'>uuid-123</dc:identifier>"
             "<meta name='cover' content='cover'/></metadata>"
             "<manifest>"
             "<item id='ch1' href='ch1.xhtml' media-type='application/xhtml+xml'/>"
             "<item id='style' href='style.css' media-type='text/css'/>"
             "<item id='ncx' href='toc.ncx' media-type='application/x-dtbncx+xml'/>"
             "<item id='cover' href='img/cover.jpg' media-type='image/jpeg'/>"
             "</manifest><spine toc='ncx'><itemref idref='ch1'/></spine></package>");
    add_text(zip, "OEBPS/toc.ncx",
             "<?xml version='1.0' encoding='utf-8'?><ncx xmlns='http://www.daisy.org/z3986/2005/ncx/'>"
             "<navMap><navPoint id='n1'><navLabel><text>Chapter One</text></navLabel>"
             "<content src='ch1.xhtml'/></navPoint></navMap></ncx>");
    add_text(zip, "OEBPS/ch1.xhtml",
             "<?xml version='1.0' encoding='utf-8'?><html xmlns='http://www.w3.org/1999/xhtml'><head>"
             "<link rel='stylesheet' href='style.css'/></head><body><h1>Chapter One</h1>"
             "<p>Hello <b>world</b>.</p><ul><li>one</li><li>two</li></ul>"
             "<dl><dt>Term</dt><dd>Definition</dd></dl>"
             "<p>See <a epub:type='noteref' href='#fn1'>1</a>.</p>"
             "<aside epub:type='footnote' id='fn1'><p>Footnote text.</p></aside>"
             "<p>H<sub>2</sub>O and x<sup>2</sup>.</p>"
             "<p><ruby>漢<rt>kan</rt></ruby></p>"
             "<p>Digital <i> Restrictions</i> Management.</p>"
             "<p>e- <i>kitap </i>için.</p>"
             "<p><b><i>both</i></b>.</p>"
             "<table><caption>Data</caption><tr><th rowspan='2'>A</th><th>B</th></tr>"
             "<tr><td>C</td></tr></table>"
             "<p><img src='img/cover.jpg' alt='Cover'/></p></body></html>");
    add_text(zip, "OEBPS/style.css", "h1 { font-size: 2em; } p { margin: 1em 0; }");
    zip.add("OEBPS/img/cover.jpg", std::vector<std::uint8_t>{0xff, 0xd8, 0xff, 0xd9});
    zip.close();
    return path;
}

std::string make_nested_epub(const std::string &path) {
    ce::ZipWriter zip;
    zip.open(path);
    add_text(zip, "META-INF/container.xml",
             "<?xml version='1.0'?><container xmlns='urn:oasis:names:tc:opendocument:xmlns:container' "
             "version='1.0'><rootfiles><rootfile full-path='OEBPS/content.opf' "
             "media-type='application/oebps-package+xml'/></rootfiles></container>");
    add_text(zip, "OEBPS/content.opf",
             "<?xml version='1.0' encoding='utf-8'?>"
             "<package xmlns='http://www.idpf.org/2007/opf' version='2.0' unique-identifier='id'>"
             "<metadata xmlns:dc='http://purl.org/dc/elements/1.1/'>"
             "<dc:title>Nested Book</dc:title><dc:language>en</dc:language>"
             "<dc:identifier id='id'>nested</dc:identifier></metadata>"
             "<manifest><item id='ch1' href='../text/ch1.xhtml' media-type='application/xhtml+xml'/>"
             "<item id='pic' href='../images/pic.png' media-type='image/png'/>"
             "<item id='pic2' href='images/pic.png' media-type='image/png'/></manifest>"
             "<spine><itemref idref='ch1'/></spine></package>");
    add_text(zip, "text/ch1.xhtml",
             "<?xml version='1.0' encoding='utf-8'?><html xmlns='http://www.w3.org/1999/xhtml'>"
             "<body><h1>Nested</h1><p>Outside the OPF directory.</p>"
             "<p><img src='../../images/pic.png' alt='Nested image'/></p>"
             "<p>See <a epub:type='noteref' href='#fn1'>1</a>.</p>"
             "<aside id='fn1' epub:type='footnote'><p>Nested note.</p></aside>"
             "</body></html>");
    zip.add("images/pic.png", std::vector<std::uint8_t>{'O', 'U', 'T', 'S', 'I', 'D', 'E'});
    zip.add("OEBPS/images/pic.png", std::vector<std::uint8_t>{'I', 'N', 'S', 'I', 'D', 'E'});
    zip.close();
    return path;
}

std::vector<char> read_bytes(const std::string &path) {
    std::ifstream stream(path, std::ios::binary);
    return std::vector<char>(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

void write_bytes(const std::string &path, const std::vector<char> &bytes) {
    std::ofstream stream(path, std::ios::binary);
    stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

std::size_t find_signature(const std::vector<char> &bytes, const char *signature) {
    for (std::size_t i = 0; i + 4 <= bytes.size(); ++i) {
        if (std::memcmp(bytes.data() + i, signature, 4) == 0) {
            return i;
        }
    }
    return std::string::npos;
}

void patch_u32(std::vector<char> &bytes, std::size_t offset, std::uint32_t value) {
    std::memcpy(bytes.data() + offset, &value, sizeof(value));
}

void patch_u16(std::vector<char> &bytes, std::size_t offset, std::uint16_t value) {
    std::memcpy(bytes.data() + offset, &value, sizeof(value));
}

std::string make_minimal_epub_without_spine(const std::string &path) {
    ce::ZipWriter zip;
    zip.open(path);
    add_text(zip, "META-INF/container.xml",
             "<?xml version='1.0'?><container xmlns='urn:oasis:names:tc:opendocument:xmlns:container' "
             "version='1.0'><rootfiles><rootfile full-path='content.opf' "
             "media-type='application/oebps-package+xml'/></rootfiles></container>");
    add_text(zip, "content.opf",
             "<?xml version='1.0' encoding='utf-8'?>"
             "<package xmlns='http://www.idpf.org/2007/opf' version='2.0' unique-identifier='id'>"
             "<metadata xmlns:dc='http://purl.org/dc/elements/1.1/'>"
             "<dc:title>No Spine</dc:title><dc:language>en</dc:language>"
             "<dc:identifier id='id'>nospine</dc:identifier></metadata>"
             "<manifest><item id='ch1' href='ch1.xhtml' media-type='application/xhtml+xml'/></manifest>"
             "<spine></spine></package>");
    add_text(zip, "ch1.xhtml",
             "<?xml version='1.0' encoding='utf-8'?><html xmlns='http://www.w3.org/1999/xhtml'>"
             "<body><p>Fallback content.</p></body></html>");
    zip.close();
    return path;
}

std::string make_epub_with_spine_flags(const std::string &path, const std::string &second_linear) {
    ce::ZipWriter zip;
    zip.open(path);
    add_text(zip, "META-INF/container.xml",
             "<?xml version='1.0'?><container xmlns='urn:oasis:names:tc:opendocument:xmlns:container' "
             "version='1.0'><rootfiles><rootfile full-path='content.opf' "
             "media-type='application/oebps-package+xml'/></rootfiles></container>");
    add_text(zip, "content.opf",
             "<?xml version='1.0'?><package xmlns='http://www.idpf.org/2007/opf' version='2.0'>"
             "<metadata xmlns:dc='http://purl.org/dc/elements/1.1/'><dc:title>Spine</dc:title>"
             "<dc:language>en</dc:language></metadata>"
             "<manifest><item id='ch1' href='ch1.xhtml' media-type='application/xhtml+xml'/>"
             "<item id='ch2' href='ch2.xhtml' media-type='application/xhtml+xml'/></manifest>"
             "<spine><itemref idref='ch1'/><itemref idref='ch2' linear='" +
                 second_linear + "'/></spine></package>");
    add_text(zip, "ch1.xhtml", "<html><body><p>First chapter.</p></body></html>");
    add_text(zip, "ch2.xhtml", "<html><body><p>Second chapter.</p></body></html>");
    zip.close();
    return path;
}

} // namespace

TEST_CASE("reads a minimal EPUB") {
    const std::string path = temp_epub_path();
    make_epub(path);
    ce::Log log(0);
    const ce::Book book = ce::EpubReader::read(path, log);
    REQUIRE(book.metadata.title == "Test Book");
    REQUIRE(book.metadata.authors.size() == 1);
    REQUIRE(book.metadata.authors[0].name == "Test Author");
    REQUIRE(book.metadata.authors[0].file_as == "Author, Test");
    REQUIRE(book.spine.size() == 1);
    REQUIRE(book.cover_href() == "img/cover.jpg");
    REQUIRE(book.toc.size() == 1);
    REQUIRE(book.toc[0].title == "Chapter One");
    REQUIRE(book.toc[0].href == "ch1.xhtml");
    REQUIRE(book.manifest_by_href("ch1.xhtml") != nullptr);
    std::filesystem::remove(path);
}

TEST_CASE("resolves manifest hrefs that escape the OPF directory") {
    const std::string path = temp_epub_path();
    make_nested_epub(path);
    ce::Log log(0);
    const ce::Book book = ce::EpubReader::read(path, log);
    REQUIRE(book.spine.size() == 1);
    REQUIRE(book.manifest.size() == 3);
    REQUIRE(book.manifest[0].href == "../text/ch1.xhtml");
    REQUIRE(book.manifest[0].archive_path == "text/ch1.xhtml");
    REQUIRE(book.manifest_by_href("../text/ch1.xhtml") != nullptr);
    REQUIRE(book.manifest_by_href("text/ch1.xhtml") != nullptr);

    ce::MarkdownOptions options;
    options.keep_images = true;
    options.image_prefix = "images";
    const auto rendered = ce::MarkdownRenderer::render(book, options, log);
    REQUIRE(rendered.text.find("# Nested") != std::string::npos);
    REQUIRE(rendered.text.find("Outside the OPF directory.") != std::string::npos);
    REQUIRE(rendered.text.find("![Nested image](images/000000.png)") != std::string::npos);
    REQUIRE(rendered.text.find("See [^1].") != std::string::npos);
    REQUIRE(rendered.text.find("[^1]: Nested note.") != std::string::npos);
    REQUIRE(rendered.used_images.size() == 1);
    REQUIRE(rendered.used_images[0] == "../images/pic.png");
    const auto images = ce::collect_images(book, rendered.used_images, options.image_prefix);
    REQUIRE(images.size() == 1);
    REQUIRE(images[0].href == "../images/pic.png");
    const auto image_bytes = images[0].item->decoded_bytes();
    REQUIRE(std::string(image_bytes.begin(), image_bytes.end()) == "OUTSIDE");
    std::filesystem::remove(path);
}

TEST_CASE("manifest item text honours its encoding") {
    ce::ManifestItem item;
    item.data = {'c', 'a', 'f', 0xe9};
    item.encoding = "windows-1252";
    REQUIRE(item.text() == "caf\xc3\xa9");
}

TEST_CASE("renders EPUB HTML as Markdown with images") {
    const std::string path = temp_epub_path();
    make_epub(path);
    ce::Log log(0);
    const ce::Book book = ce::EpubReader::read(path, log);
    ce::MarkdownOptions options;
    options.keep_images = true;
    options.keep_links = true;
    options.image_prefix = "images";
    options.inline_toc = true;
    const auto rendered = ce::MarkdownRenderer::render(book, options, log);
    REQUIRE(rendered.text.find("# Table of Contents") != std::string::npos);
    REQUIRE(rendered.text.find("- Chapter One") != std::string::npos);
    REQUIRE(rendered.text.find("# Chapter One") != std::string::npos);
    REQUIRE(rendered.text.find("Hello **world**.") != std::string::npos);
    REQUIRE(rendered.text.find("- one") != std::string::npos);
    REQUIRE(rendered.text.find("Term\n: Definition") != std::string::npos);
    REQUIRE(rendered.text.find("See [^1].") != std::string::npos);
    REQUIRE(rendered.text.find("[^1]: Footnote text.") != std::string::npos);
    REQUIRE(rendered.text.find("Footnote text.") == rendered.text.rfind("Footnote text."));
    REQUIRE(rendered.text.find("H<sub>2</sub>O and x<sup>2</sup>.") != std::string::npos);
    REQUIRE(rendered.text.find("<ruby>漢<rt>kan</rt></ruby>") != std::string::npos);
    REQUIRE(rendered.text.find("Digital *Restrictions* Management.") != std::string::npos);
    REQUIRE(rendered.text.find("e- *kitap* için.") != std::string::npos);
    REQUIRE(rendered.text.find("***both***.") != std::string::npos);
    REQUIRE(rendered.text.find("Data") != std::string::npos);
    REQUIRE(rendered.text.find("| **A** | **B** |") != std::string::npos);
    REQUIRE(rendered.text.find("|  | C |") != std::string::npos);
    REQUIRE(rendered.text.find("![Cover](images/000000.jpg)") != std::string::npos);
    REQUIRE(rendered.used_images.size() == 1);
    const auto images = ce::collect_images(book, rendered.used_images, "images");
    REQUIRE(images.size() == 1);
    REQUIRE(images[0].name == "images/000000.jpg");
    std::filesystem::remove(path);
}

TEST_CASE("falls back to HTML manifest items when the spine is empty") {
    const std::string path = temp_epub_path();
    make_minimal_epub_without_spine(path);
    ce::Log log(0);
    const ce::Book book = ce::EpubReader::read(path, log);
    REQUIRE(book.spine.size() == 1);
    REQUIRE(book.spine[0].manifest_index == 0);
    ce::MarkdownOptions options;
    const auto rendered = ce::MarkdownRenderer::render(book, options, log);
    REQUIRE(rendered.text.find("Fallback content.") != std::string::npos);
    std::filesystem::remove(path);
}

TEST_CASE("rejects a truncated ZIP") {
    const std::string path = temp_epub_path();
    {
        std::ofstream stream(path, std::ios::binary);
        stream << "PK\x03\x04broken";
    }
    ce::Log log(0);
    REQUIRE_THROWS_AS(ce::EpubReader::read(path, log), ce::Error);
    std::filesystem::remove(path);
}

TEST_CASE("rejects Adobe DRM") {
    const std::string path = temp_epub_path();
    ce::ZipWriter zip;
    zip.open(path);
    add_text(zip, "META-INF/container.xml",
             "<?xml version='1.0'?><container xmlns='urn:oasis:names:tc:opendocument:xmlns:container' "
             "version='1.0'><rootfiles><rootfile full-path='content.opf' "
             "media-type='application/oebps-package+xml'/></rootfiles></container>");
    add_text(zip, "content.opf",
             "<?xml version='1.0'?><package xmlns='http://www.idpf.org/2007/opf' version='2.0'>"
             "<metadata xmlns:dc='http://purl.org/dc/elements/1.1/'><dc:title>DRM</dc:title></metadata>"
             "<manifest><item id='ch1' href='ch1.xhtml' media-type='application/xhtml+xml'/></manifest>"
             "<spine><itemref idref='ch1'/></spine></package>");
    add_text(zip, "META-INF/rights.xml",
             "<?xml version='1.0'?><rights xmlns='http://ns.adobe.com/adept'><licenseToken/></rights>");
    add_text(zip, "ch1.xhtml", "<html><body><p>Encrypted.</p></body></html>");
    zip.close();
    ce::Log log(0);
    try {
        ce::EpubReader::read(path, log);
        FAIL("Expected Adobe DRM rejection");
    } catch (const ce::Error &error) {
        REQUIRE(std::string(error.what()).find("Adobe DRM") != std::string::npos);
    }
    std::filesystem::remove(path);
}

TEST_CASE("rejects encrypted EPUB content") {
    const std::string path = temp_epub_path();
    ce::ZipWriter zip;
    zip.open(path);
    add_text(zip, "META-INF/container.xml",
             "<?xml version='1.0'?><container xmlns='urn:oasis:names:tc:opendocument:xmlns:container' "
             "version='1.0'><rootfiles><rootfile full-path='content.opf' "
             "media-type='application/oebps-package+xml'/></rootfiles></container>");
    add_text(zip, "content.opf",
             "<?xml version='1.0'?><package xmlns='http://www.idpf.org/2007/opf' version='2.0'>"
             "<metadata xmlns:dc='http://purl.org/dc/elements/1.1/'><dc:title>Encrypted</dc:title></metadata>"
             "<manifest><item id='ch1' href='ch1.xhtml' media-type='application/xhtml+xml'/></manifest>"
             "<spine><itemref idref='ch1'/></spine></package>");
    add_text(zip, "META-INF/encryption.xml",
             "<?xml version='1.0'?><encryption xmlns='urn:oasis:names:tc:opendocument:xmlns:container' "
             "xmlns:enc='http://www.w3.org/2001/04/xmlenc#'><enc:EncryptedData>"
             "<enc:EncryptionMethod Algorithm='http://www.w3.org/2001/04/xmlenc#aes128-cbc'/>"
             "<enc:CipherData><enc:CipherReference URI='ch1.xhtml'/></enc:CipherData>"
             "</enc:EncryptedData></encryption>");
    add_text(zip, "ch1.xhtml", "<html><body><p>Encrypted.</p></body></html>");
    zip.close();
    ce::Log log(0);
    REQUIRE_THROWS_AS(ce::EpubReader::read(path, log), ce::Error);
    std::filesystem::remove(path);
}

TEST_CASE("rejects an encrypted ZIP entry") {
    const std::string path = temp_epub_path();
    {
        ce::ZipWriter zip;
        zip.open(path);
        zip.add("a.txt", std::string("hello"));
        zip.close();
    }
    auto bytes = read_bytes(path);
    const auto central = find_signature(bytes, "PK\x01\x02");
    REQUIRE(central != std::string::npos);
    patch_u16(bytes, central + 8, static_cast<std::uint16_t>(1));
    const auto local = find_signature(bytes, "PK\x03\x04");
    REQUIRE(local != std::string::npos);
    patch_u16(bytes, local + 6, static_cast<std::uint16_t>(1));
    write_bytes(path, bytes);

    ce::ZipReader reader;
    reader.open(path);
    try {
        (void)reader.read("a.txt");
        FAIL("Expected encrypted entry rejection");
    } catch (const ce::Error &error) {
        REQUIRE(std::string(error.what()).find("encrypted") != std::string::npos);
    }
    std::filesystem::remove(path);
}

TEST_CASE("rejects a ZIP entry that claims an unsafe uncompressed size") {
    const std::string path = temp_epub_path();
    {
        ce::ZipWriter zip;
        zip.open(path);
        zip.add("a.txt", std::string("hello"));
        zip.close();
    }
    auto bytes = read_bytes(path);
    const auto central = find_signature(bytes, "PK\x01\x02");
    REQUIRE(central != std::string::npos);
    patch_u32(bytes, central + 24, 300u * 1024u * 1024u);
    const auto local = find_signature(bytes, "PK\x03\x04");
    REQUIRE(local != std::string::npos);
    patch_u32(bytes, local + 22, 300u * 1024u * 1024u);
    write_bytes(path, bytes);

    ce::ZipReader reader;
    reader.open(path);
    try {
        (void)reader.read("a.txt");
        FAIL("Expected ZIP size limit rejection");
    } catch (const ce::Error &error) {
        REQUIRE(std::string(error.what()).find("too large") != std::string::npos);
    }
    std::filesystem::remove(path);
}

TEST_CASE("includes non-linear spine items") {
    const std::string path = temp_epub_path();
    make_epub_with_spine_flags(path, "no");
    ce::Log log(0);
    const ce::Book book = ce::EpubReader::read(path, log);
    REQUIRE(book.spine.size() == 2);
    REQUIRE_FALSE(book.spine[1].linear);
    ce::MarkdownOptions options;
    const auto rendered = ce::MarkdownRenderer::render(book, options, log);
    REQUIRE(rendered.text.find("First chapter.") != std::string::npos);
    REQUIRE(rendered.text.find("Second chapter.") != std::string::npos);
    std::filesystem::remove(path);
}

TEST_CASE("computes standard CRC-32") {
    constexpr char TEXT[] = "123456789";
    REQUIRE(ce::crc32(0, TEXT, 9) == 0xcbf43926U);
    REQUIRE(ce::crc32(0, nullptr, 0) == 0U);

    std::vector<std::uint8_t> data(4099);
    for (std::size_t i = 0; i < data.size(); ++i) {
        data[i] = static_cast<std::uint8_t>((i * 37U + 11U) & 0xffU);
    }
    for (std::size_t offset = 0; offset < 8; ++offset) {
        for (std::size_t size = 0; size + offset <= data.size(); size += 137) {
            REQUIRE(ce::crc32(0, data.data() + offset, size) ==
                    static_cast<std::uint32_t>(mz_crc32(0, data.data() + offset, size)));
        }
    }
}

TEST_CASE("copies compressed ZIP entries without recompression") {
    const std::string source = temp_epub_path();
    const std::string destination = temp_epub_path();
    const std::vector<std::uint8_t> stored{1, 2, 3, 4, 5};
    {
        ce::ZipWriter zip;
        zip.open(source);
        zip.add("deflated.txt", std::string(4096, 'a'));
        zip.add("stored.bin", stored, 0);
        zip.close();
    }

    ce::ZipReader reader;
    reader.open(source);
    ce::ZipEntryInfo deflated_info{};
    const auto deflated = reader.read_compressed("deflated.txt", deflated_info);
    REQUIRE(deflated_info.method == 8);
    REQUIRE(deflated_info.uncompressed_size == 4096);
    REQUIRE(deflated_info.crc32 == ce::crc32(0, std::string(4096, 'a').data(), 4096));
    ce::ZipEntryInfo stored_info{};
    const auto stored_copy = reader.read_compressed("stored.bin", stored_info);
    REQUIRE(stored_info.method == 0);
    REQUIRE(stored_copy == stored);

    {
        ce::ZipWriter zip;
        zip.open(destination);
        zip.add_raw("images/copy.txt", deflated, deflated_info.method, deflated_info.crc32,
                    deflated_info.uncompressed_size);
        zip.add_raw("images/copy.bin", stored_copy, stored_info.method, stored_info.crc32,
                    stored_info.uncompressed_size);
        zip.close();
    }

    ce::ZipReader copy;
    copy.open(destination);
    REQUIRE(copy.read("images/copy.txt") == std::vector<std::uint8_t>(4096, 'a'));
    REQUIRE(copy.read("images/copy.bin") == stored);
    std::filesystem::remove(source);
    std::filesystem::remove(destination);
}

TEST_CASE("verifies image payloads and rejects corrupt ones") {
    const std::string source = temp_epub_path();
    {
        ce::ZipWriter zip;
        zip.open(source);
        zip.add("image.bin", std::string(8192, 'z'));
        zip.close();
    }
    ce::ZipReader reader;
    reader.open(source);
    ce::ZipEntryInfo info{};
    auto raw = reader.read_compressed("image.bin", info);

    ce::ManifestItem item;
    item.archive_path = "image.bin";
    item.compression_method = info.method;
    item.crc32_value = info.crc32;
    item.uncompressed_size = info.uncompressed_size;
    item.compressed_data = raw;
    REQUIRE(item.decoded_bytes() == std::vector<std::uint8_t>(8192, 'z'));
    item.verify();

    REQUIRE(raw.size() > 2);
    item.compressed_data[raw.size() / 2] ^= 0xff;
    REQUIRE_THROWS_AS(item.verify(), ce::Error);
    REQUIRE_THROWS_AS(item.decoded_bytes(), ce::Error);

    const std::string stored_path = temp_epub_path();
    {
        ce::ZipWriter zip;
        zip.open(stored_path);
        zip.add("stored.bin", std::string(1024, 'q'), 0);
        zip.close();
    }
    ce::ZipReader stored_reader;
    stored_reader.open(stored_path);
    ce::ZipEntryInfo stored_info{};
    const auto stored_raw = stored_reader.read_compressed("stored.bin", stored_info);
    ce::ManifestItem stored_item;
    stored_item.archive_path = "stored.bin";
    stored_item.compression_method = stored_info.method;
    stored_item.crc32_value = stored_info.crc32;
    stored_item.uncompressed_size = stored_info.uncompressed_size;
    stored_item.compressed_data = stored_raw;
    stored_item.verify();
    REQUIRE(stored_item.decoded_bytes() == std::vector<std::uint8_t>(1024, 'q'));

    std::filesystem::remove(source);
    std::filesystem::remove(stored_path);
}

TEST_CASE("skips a spine item whose manifest id is missing") {
    const std::string path = temp_epub_path();
    ce::ZipWriter zip;
    zip.open(path);
    add_text(zip, "META-INF/container.xml",
             "<?xml version='1.0'?><container xmlns='urn:oasis:names:tc:opendocument:xmlns:container' "
             "version='1.0'><rootfiles><rootfile full-path='content.opf' "
             "media-type='application/oebps-package+xml'/></rootfiles></container>");
    add_text(zip, "content.opf",
             "<?xml version='1.0'?><package xmlns='http://www.idpf.org/2007/opf' version='2.0'>"
             "<metadata xmlns:dc='http://purl.org/dc/elements/1.1/'><dc:title>Missing</dc:title></metadata>"
             "<manifest><item id='ch1' href='ch1.xhtml' media-type='application/xhtml+xml'/></manifest>"
             "<spine><itemref idref='does-not-exist'/></spine></package>");
    add_text(zip, "ch1.xhtml", "<html><body><p>Recovered content.</p></body></html>");
    zip.close();
    ce::Log log(0);
    const ce::Book book = ce::EpubReader::read(path, log);
    REQUIRE(book.spine.size() == 1);
    REQUIRE(book.spine[0].manifest_index == 0);
    std::filesystem::remove(path);
}

#include "support.hpp"

#include <atomic>
#include <chrono>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#include "ce/log.hpp"
#include "ce/zip.hpp"

namespace ce::test {

namespace {

std::atomic<std::uint64_t> counter{0};

std::string next_suffix() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto serial = counter.fetch_add(1, std::memory_order_relaxed);
    return std::to_string(stamp) + "_" + std::to_string(serial);
}

} // namespace

TempDir::TempDir() : path_(std::filesystem::temp_directory_path() / ("ce_test_" + next_suffix())) {
    std::filesystem::create_directories(path_);
}

TempDir::~TempDir() {
    std::error_code ignored;
    std::filesystem::remove_all(path_, ignored);
}

std::filesystem::path TempDir::operator/(std::string_view name) const {
    return path_ / std::filesystem::path(std::string(name));
}

std::string container_xml(std::string_view opf_path) {
    return "<?xml version='1.0'?><container "
           "xmlns='urn:oasis:names:tc:opendocument:xmlns:container' version='1.0'><rootfiles>"
           "<rootfile full-path='" +
           std::string(opf_path) +
           "' media-type='application/oebps-package+xml'/></rootfiles></container>";
}

std::string minimal_opf(std::string_view title, std::string_view manifest, std::string_view spine,
                        std::string_view metadata_extra) {
    return "<?xml version='1.0' encoding='utf-8'?>"
           "<package xmlns='http://www.idpf.org/2007/opf' version='2.0' unique-identifier='id'>"
           "<metadata xmlns:dc='http://purl.org/dc/elements/1.1/' "
           "xmlns:opf='http://www.idpf.org/2007/opf'>"
           "<dc:title>" +
           std::string(title) + "</dc:title><dc:language>en</dc:language>" +
           "<dc:identifier id='id' opf:scheme='uuid'>uuid-123</dc:identifier>" + std::string(metadata_extra) +
           "</metadata><manifest>" + std::string(manifest) + "</manifest><spine>" + std::string(spine) +
           "</spine></package>";
}

void write_basic_epub(const std::filesystem::path &path, std::string_view html, std::string_view css,
                      std::string_view title) {
    ZipWriter zip;
    zip.open(path.string());
    zip.add("mimetype", "application/epub+zip");
    zip.add("META-INF/container.xml", container_xml("OEBPS/content.opf"));

    std::string manifest =
        "<item id='ch1' href='ch1.xhtml' media-type='application/xhtml+xml'/>";
    if (!css.empty()) {
        manifest += "<item id='style' href='style.css' media-type='text/css'/>";
    }

    zip.add("OEBPS/content.opf", minimal_opf(title, manifest, "<itemref idref='ch1'/>"));
    zip.add("OEBPS/ch1.xhtml", std::string(html));
    if (!css.empty()) {
        zip.add("OEBPS/style.css", std::string(css));
    }
    zip.close();
}

ManifestItem make_html_item(std::string id, std::string href, std::string html) {
    ManifestItem item;
    item.id = std::move(id);
    item.href = std::move(href);
    item.archive_path = item.href;
    item.media_type = "application/xhtml+xml";
    item.data.assign(html.begin(), html.end());
    return item;
}

Book make_book(std::vector<ManifestItem> items) {
    Book book;
    book.metadata.title = "Test";
    book.metadata.language = "en";
    for (std::size_t i = 0; i < items.size(); ++i) {
        book.spine.push_back(SpineItem{items[i].id, true, i});
    }
    book.manifest = std::move(items);
    return book;
}

std::string render_markdown(const std::string &html, const MarkdownOptions &options) {
    Book book = make_book({make_html_item("ch1", "ch1.xhtml", html)});
    Log log(0);
    return MarkdownRenderer::render(book, options, log).text;
}

std::string render_plain(const std::string &html, const MarkdownOptions &options) {
    Book book = make_book({make_html_item("ch1", "ch1.xhtml", html)});
    Log log(0);
    return PlainTextRenderer::render(book, options, log).text;
}

std::vector<std::uint8_t> read_file(const std::filesystem::path &path) {
    std::ifstream stream(path, std::ios::binary);
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

} // namespace ce::test

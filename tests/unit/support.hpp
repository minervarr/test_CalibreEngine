#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "ce/epub.hpp"
#include "ce/markdown.hpp"

namespace ce::test {

// Owns a unique temporary directory and removes it on scope exit, including
// when a Catch2 assertion throws.
class TempDir {
  public:
    TempDir();
    ~TempDir();
    TempDir(const TempDir &) = delete;
    TempDir &operator=(const TempDir &) = delete;
    TempDir(TempDir &&) = delete;
    TempDir &operator=(TempDir &&) = delete;

    [[nodiscard]] const std::filesystem::path &path() const {
        return path_;
    }
    [[nodiscard]] std::filesystem::path operator/(std::string_view name) const;
    [[nodiscard]] std::string string() const {
        return path_.string();
    }

  private:
    std::filesystem::path path_;
};

[[nodiscard]] std::string container_xml(std::string_view opf_path);
[[nodiscard]] std::string minimal_opf(std::string_view title, std::string_view manifest, std::string_view spine,
                                      std::string_view metadata_extra = {});

// Builds a small EPUB with one XHTML chapter and, optionally, a stylesheet.
void write_basic_epub(const std::filesystem::path &path, std::string_view html, std::string_view css = {},
                      std::string_view title = "Test Book");

[[nodiscard]] ManifestItem make_html_item(std::string id, std::string href, std::string html);
[[nodiscard]] Book make_book(std::vector<ManifestItem> items);
[[nodiscard]] std::string render_markdown(const std::string &html, const MarkdownOptions &options = {});
[[nodiscard]] std::string render_plain(const std::string &html, const MarkdownOptions &options = {});

[[nodiscard]] std::vector<std::uint8_t> read_file(const std::filesystem::path &path);

} // namespace ce::test

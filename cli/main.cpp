#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ce/epub.hpp"
#include "ce/error.hpp"
#include "ce/log.hpp"
#include "ce/markdown.hpp"
#include "ce/options.hpp"
#include "ce/txtz.hpp"
#include "ce/version.hpp"

namespace {

using ce::OptionRegistry;
using ce::OptionSpec;
using ce::OptionType;
using ce::OptionValue;

constexpr const char *USAGE = "ce-convert input_file output_file [options]\n"
                              "\n"
                              "Convert an e-book. The first release supports EPUB input and TXT, TXTZ\n"
                              "and Markdown output.\n"
                              "\n"
                              "The output format is inferred from output_file's extension. Use .txtz\n"
                              "for a ZIP containing index.txt, images/ and metadata.opf. Use .md for a\n"
                              "Markdown file with a sibling <name>_images directory.\n"
                              "\n"
                              "Example:\n"
                              "  ce-convert book.epub book.txtz --txt-output-formatting=markdown \\\n"
                              "      --keep-image-references\n";

std::int64_t value_as_int(const std::map<std::string, OptionValue> &values, const std::string &name,
                          std::int64_t fallback) {
    const auto it = values.find(name);
    if (it == values.end()) {
        return fallback;
    }
    if (const auto *value = std::get_if<std::int64_t>(&it->second)) {
        return *value;
    }
    if (const auto *value = std::get_if<double>(&it->second)) {
        return static_cast<std::int64_t>(*value);
    }
    if (const auto *value = std::get_if<bool>(&it->second)) {
        return *value ? 1 : 0;
    }
    return fallback;
}

double value_as_double(const std::map<std::string, OptionValue> &values, const std::string &name, double fallback) {
    const auto it = values.find(name);
    if (it == values.end()) {
        return fallback;
    }
    if (const auto *value = std::get_if<double>(&it->second)) {
        return *value;
    }
    if (const auto *value = std::get_if<std::int64_t>(&it->second)) {
        return static_cast<double>(*value);
    }
    return fallback;
}

std::string lower_extension(const std::filesystem::path &path) {
    std::string extension = path.extension().string();
    for (auto &c : extension) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return extension;
}

void add_options(OptionRegistry &registry) {
    registry.add(OptionSpec{"help", 'h', OptionType::Bool, false, {}, "Show this help and exit.", "GENERAL"});
    registry.add(OptionSpec{"version", '\0', OptionType::Bool, false, {}, "Show the version and exit.", "GENERAL"});
    registry.add(OptionSpec{"verbose",
                            'v',
                            OptionType::Integer,
                            std::int64_t{0},
                            {},
                            "Increase verbosity. Repeat for more detail.",
                            "GENERAL"});

    registry.add(OptionSpec{"txt-output-formatting",
                            '\0',
                            OptionType::Enum,
                            std::string("plain"),
                            {"plain", "markdown"},
                            "Formatting used within TXT output.",
                            "TXT OUTPUT"});
    registry.add(OptionSpec{"keep-image-references",
                            '\0',
                            OptionType::Bool,
                            false,
                            {},
                            "Write image references into Markdown output.",
                            "TXT OUTPUT"});
    registry.add(
        OptionSpec{"keep-links", '\0', OptionType::Bool, false, {}, "Keep links in Markdown output.", "TXT OUTPUT"});
    registry.add(OptionSpec{"use-alt-text-for-images",
                            '\0',
                            OptionType::Bool,
                            false,
                            {},
                            "Replace images with their alt text when image references are disabled.",
                            "TXT OUTPUT"});
    registry.add(OptionSpec{"newline",
                            'n',
                            OptionType::Enum,
                            std::string("system"),
                            {"system", "unix", "old_mac", "windows"},
                            "Newline style for text output.",
                            "TXT OUTPUT"});
    registry.add(OptionSpec{"txt-output-encoding",
                            '\0',
                            OptionType::String,
                            std::string("utf-8"),
                            {},
                            "Character encoding for TXT output. Only UTF-8 is implemented.",
                            "TXT OUTPUT"});
    registry.add(OptionSpec{"inline-toc",
                            '\0',
                            OptionType::Bool,
                            false,
                            {},
                            "Add a table of contents at the beginning of text output.",
                            "TXT OUTPUT"});
    registry.add(OptionSpec{"max-line-length",
                            '\0',
                            OptionType::Integer,
                            std::int64_t{0},
                            {},
                            "Maximum line length for text output. 0 disables wrapping.",
                            "TXT OUTPUT"});
    registry.add(OptionSpec{"force-max-line-length",
                            '\0',
                            OptionType::Bool,
                            false,
                            {},
                            "Force max-line-length even when no space is available.",
                            "TXT OUTPUT"});
    registry.add(OptionSpec{"extra-css",
                            '\0',
                            OptionType::String,
                            std::string(""),
                            {},
                            "Path to a CSS file applied after the book's own stylesheets.",
                            "CONVERSION"});
    registry.add(OptionSpec{"filter-css",
                            '\0',
                            OptionType::String,
                            std::string(""),
                            {},
                            "Comma-separated CSS properties to ignore during rendering.",
                            "CONVERSION"});
    registry.add(OptionSpec{"smarten-punctuation",
                            '\0',
                            OptionType::Bool,
                            false,
                            {},
                            "Convert straight quotes and dashes to typographic punctuation (not implemented).",
                            "TXT OUTPUT"});
    registry.add(OptionSpec{"remove-paragraph-spacing",
                            '\0',
                            OptionType::Bool,
                            false,
                            {},
                            "Remove blank lines between paragraphs (not implemented).",
                            "TXT OUTPUT"});
    registry.add(OptionSpec{"insert-blank-line",
                            '\0',
                            OptionType::Bool,
                            false,
                            {},
                            "Insert a blank line between paragraphs (not implemented).",
                            "TXT OUTPUT"});
    registry.add(OptionSpec{"search-replace",
                            '\0',
                            OptionType::String,
                            std::string(""),
                            {},
                            "Search and replace expressions (not implemented).",
                            "TXT OUTPUT"});
    registry.add(OptionSpec{
        "markdown-compat", '\0', OptionType::Enum, std::string("gfm"), std::vector<std::string>{"gfm", "calibre"},
        "Markdown flavour. 'gfm' produces cleaner output; 'calibre' mirrors calibre's escaping.", "MARKDOWN"});
    registry.add(OptionSpec{"markdown-front-matter",
                            '\0',
                            OptionType::Bool,
                            false,
                            {},
                            "Prepend YAML front matter with book metadata to Markdown output.",
                            "MARKDOWN"});
    registry.add(OptionSpec{"image-dir",
                            '\0',
                            OptionType::String,
                            std::string(""),
                            {},
                            "Directory name used for image links (default: images or <name>_images for .md).",
                            "MARKDOWN"});
    registry.add(OptionSpec{
        "deterministic", '\0', OptionType::Bool, false, {}, "Produce reproducible output where possible.", "GENERAL"});

    registry.add(OptionSpec{"input-profile",
                            '\0',
                            OptionType::String,
                            std::string("default"),
                            {},
                            "Input device profile. Only 'default' is implemented.",
                            "CONVERSION"});
    registry.add(OptionSpec{"input-encoding",
                            '\0',
                            OptionType::String,
                            std::string(""),
                            {},
                            "Override the input text encoding (for example windows-1252).",
                            "CONVERSION"});
    registry.add(OptionSpec{"output-profile",
                            '\0',
                            OptionType::String,
                            std::string("default"),
                            {},
                            "Output device profile. Only 'default' is implemented.",
                            "CONVERSION"});
    registry.add(OptionSpec{"base-font-size",
                            '\0',
                            OptionType::Number,
                            0.0,
                            {},
                            "Base font size in points used while resolving relative CSS sizes.",
                            "CONVERSION"});
    registry.add(OptionSpec{"debug-pipeline",
                            '\0',
                            OptionType::String,
                            std::string(""),
                            {},
                            "Dump intermediate files to this directory.",
                            "CONVERSION"});

    registry.add(
        OptionSpec{"title", '\0', OptionType::String, std::string(""), {}, "Override the book title.", "METADATA"});
    registry.add(OptionSpec{
        "authors", '\0', OptionType::String, std::string(""), {}, "Override authors, comma separated.", "METADATA"});
    registry.add(OptionSpec{
        "language", '\0', OptionType::String, std::string(""), {}, "Override the language code.", "METADATA"});
    registry.add(
        OptionSpec{"publisher", '\0', OptionType::String, std::string(""), {}, "Override the publisher.", "METADATA"});
    registry.add(OptionSpec{
        "pubdate", '\0', OptionType::String, std::string(""), {}, "Override the publication date.", "METADATA"});
    registry.add(
        OptionSpec{"series", '\0', OptionType::String, std::string(""), {}, "Override the series name.", "METADATA"});
    registry.add(
        OptionSpec{"series-index", '\0', OptionType::Number, 0.0, {}, "Override the series index.", "METADATA"});
}

std::vector<std::string> split_csv(const std::string &text) {
    std::vector<std::string> result;
    std::size_t start = 0;
    while (start <= text.size()) {
        auto end = text.find(',', start);
        if (end == std::string::npos) {
            end = text.size();
        }
        std::string part = text.substr(start, end - start);
        const auto first = part.find_first_not_of(" \t");
        const auto last = part.find_last_not_of(" \t");
        if (first != std::string::npos) {
            result.push_back(part.substr(first, last - first + 1));
        }
        if (end == text.size()) {
            break;
        }
        start = end + 1;
    }
    return result;
}

std::string yaml_quote(const std::string &text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '\\' || c == '"') {
            out.push_back('\\');
        }
        out.push_back(c);
    }
    out.push_back('"');
    return out;
}

void write_file_bytes(const std::filesystem::path &path, const void *data, std::size_t size) {
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }
    std::ofstream stream(path, std::ios::binary);
    if (!stream) {
        throw ce::Error("Cannot write debug file: " + path.string());
    }
    stream.write(static_cast<const char *>(data), static_cast<std::streamsize>(size));
}

bool safe_archive_path(const std::string &path) {
    if (path.empty()) {
        return false;
    }
    const std::filesystem::path relative(path);
    if (relative.is_absolute()) {
        return false;
    }
    for (const auto &component : relative) {
        if (component == ".." || component == ".") {
            return false;
        }
    }
    return true;
}

void dump_debug_input(const ce::Book &book, const std::string &directory, const ce::Log &log) {
    const std::filesystem::path root(directory);
    std::filesystem::create_directories(root / "input");
    std::ofstream manifest(root / "input" / "manifest.txt");
    for (const auto &item : book.manifest) {
        if (item.href.empty()) {
            continue;
        }
        if (!safe_archive_path(item.archive_path)) {
            log.warn("Skipping unsafe debug path: " + item.archive_path);
            continue;
        }
        const std::filesystem::path path = root / "input" / std::filesystem::path(item.archive_path);
        std::vector<std::uint8_t> decoded;
        const void *bytes = item.data.data();
        std::size_t size = item.data.size();
        std::uint64_t total_size = item.data.size();
        if (!item.compressed_data.empty()) {
            decoded = item.decoded_bytes();
            bytes = decoded.data();
            size = decoded.size();
            total_size = item.uncompressed_size;
        }
        write_file_bytes(path, bytes, size);
        manifest << item.id << '\t' << item.href << '\t' << item.media_type << '\t' << total_size << '\n';
    }
}

void dump_debug_output(const std::string &directory, const std::string &text, const std::string &extension) {
    const std::filesystem::path root(directory);
    std::filesystem::create_directories(root);
    const std::string name = "output" + extension;
    write_file_bytes(root / name, text.data(), text.size());
}

} // namespace

int main(int argc, char **argv) {
    OptionRegistry registry;
    add_options(registry);

    std::map<std::string, OptionValue> values;
    std::set<std::string> explicit_names;
    std::vector<std::string> positional;
    try {
        positional = registry.parse(argc, argv, values, &explicit_names);
    } catch (const std::exception &error) {
        std::cerr << "ERROR: " << error.what() << '\n';
        return 1;
    }

    if (ce::value_as_bool(values, "help", false)) {
        std::cout << registry.help(USAGE);
        return 0;
    }
    if (ce::value_as_bool(values, "version", false)) {
        std::cout << "ce-convert " << ce::CE_VERSION << '\n';
        return 0;
    }
    if (positional.size() < 2) {
        std::cout << registry.help(USAGE);
        std::cerr << "\nERROR: You must specify the input AND output files.\n";
        return 1;
    }

    const int verbosity = static_cast<int>(value_as_int(values, "verbose", 0));
    ce::Log log(verbosity > 0 ? verbosity + 1 : 1);

    std::string input = positional[0];
    std::string output = positional[1];
    if (!output.empty() && output[0] == '.' && output.rfind("..", 0) != 0 && output.find('/') == std::string::npos &&
        output.find('\\') == std::string::npos) {
        output = std::filesystem::path(input).stem().string() + output;
    }

    try {
        const std::string input_ext = lower_extension(input);
        if (input_ext != ".epub" && input_ext != ".kepub") {
            ce::fail("Unsupported input format '" + input_ext + "' (only EPUB is implemented)");
        }

        const std::string output_ext = lower_extension(output);
        if (output_ext != ".txt" && output_ext != ".txtz" && output_ext != ".md" && output_ext != ".markdown") {
            ce::fail("Unsupported output format '" + output_ext + "' (use .txt, .txtz or .md)");
        }

        std::string formatting = ce::value_as_string(values, "txt-output-formatting", "plain");
        const bool output_is_markdown = output_ext == ".md" || output_ext == ".markdown";
        if (output_is_markdown && explicit_names.find("txt-output-formatting") == explicit_names.end()) {
            formatting = "markdown";
        }
        const bool markdown = formatting == "markdown";

        bool keep_images = ce::value_as_bool(values, "keep-image-references", false);
        if (output_is_markdown && explicit_names.find("keep-image-references") == explicit_names.end()) {
            keep_images = true;
        }
        const bool keep_links = ce::value_as_bool(values, "keep-links", false);
        const bool use_alt_text = ce::value_as_bool(values, "use-alt-text-for-images", false);
        const bool gfm = ce::value_as_string(values, "markdown-compat", "gfm") != "calibre";
        const bool front_matter = ce::value_as_bool(values, "markdown-front-matter", false);
        const bool inline_toc = ce::value_as_bool(values, "inline-toc", false);
        if (ce::value_as_bool(values, "smarten-punctuation", false)) {
            ce::fail("--smarten-punctuation is not implemented yet");
        }
        if (ce::value_as_bool(values, "remove-paragraph-spacing", false)) {
            ce::fail("--remove-paragraph-spacing is not implemented yet");
        }
        if (ce::value_as_bool(values, "insert-blank-line", false)) {
            ce::fail("--insert-blank-line is not implemented yet");
        }
        if (!ce::value_as_string(values, "search-replace", "").empty()) {
            ce::fail("--search-replace is not implemented yet");
        }
        const int max_line_length = static_cast<int>(value_as_int(values, "max-line-length", 0));
        if (max_line_length < 0) {
            ce::fail("--max-line-length must be zero or positive");
        }
        const bool force_max_line_length = ce::value_as_bool(values, "force-max-line-length", false);
        if (force_max_line_length && max_line_length == 0) {
            log.warn("--force-max-line-length has no effect without --max-line-length");
        }
        std::string extra_css;
        if (const std::string extra_css_path = ce::value_as_string(values, "extra-css", ""); !extra_css_path.empty()) {
            std::ifstream stream(extra_css_path, std::ios::binary);
            if (!stream) {
                ce::fail("Cannot read --extra-css file: " + extra_css_path);
            }
            extra_css.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
        }
        std::vector<std::string> filter_css;
        if (const std::string filter = ce::value_as_string(values, "filter-css", ""); !filter.empty()) {
            for (auto property : split_csv(filter)) {
                for (auto &c : property) {
                    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                }
                filter_css.push_back(std::move(property));
            }
        }
        const std::string debug_pipeline = ce::value_as_string(values, "debug-pipeline", "");
        const std::string input_profile = ce::value_as_string(values, "input-profile", "default");
        const std::string output_profile = ce::value_as_string(values, "output-profile", "default");
        if (input_profile != "default" || output_profile != "default") {
            log.warn("Only the default device profile is implemented; profiles are ignored");
        }

        double base_font_size = value_as_double(values, "base-font-size", 0.0);
        if (base_font_size <= 0.0) {
            base_font_size = 16.0;
        }

        log.progress(0.02, "Reading EPUB...");
        const std::string input_encoding = ce::value_as_string(values, "input-encoding", "");
        ce::EpubReadOptions read_options;
        read_options.load_images = output_ext != ".txt" || !debug_pipeline.empty();
        read_options.load_auxiliary = !debug_pipeline.empty();
        ce::Book book = ce::EpubReader::read(input, log, input_encoding, read_options);
        if (!debug_pipeline.empty()) {
            dump_debug_input(book, debug_pipeline, log);
        }

        if (const std::string title = ce::value_as_string(values, "title", ""); !title.empty()) {
            book.metadata.title = title;
        }
        if (const std::string authors = ce::value_as_string(values, "authors", ""); !authors.empty()) {
            book.metadata.authors.clear();
            for (const auto &author : split_csv(authors)) {
                book.metadata.authors.push_back(ce::Author{author, {}, "aut"});
            }
        }
        if (const std::string language = ce::value_as_string(values, "language", ""); !language.empty()) {
            book.metadata.language = language;
        }
        if (const std::string publisher = ce::value_as_string(values, "publisher", ""); !publisher.empty()) {
            book.metadata.publisher = publisher;
        }
        if (const std::string pubdate = ce::value_as_string(values, "pubdate", ""); !pubdate.empty()) {
            book.metadata.pubdate = pubdate;
        }
        if (const std::string series = ce::value_as_string(values, "series", ""); !series.empty()) {
            book.metadata.series = series;
        }
        const double series_index = value_as_double(values, "series-index", 0.0);
        if (series_index > 0.0) {
            book.metadata.series_index = series_index;
        }

        log.progress(0.15, "Converting input to text...");
        std::string image_prefix = "images";
        if (output_ext == ".md" || output_ext == ".markdown") {
            const std::string image_dir = ce::value_as_string(values, "image-dir", "");
            image_prefix = image_dir.empty() ? (std::filesystem::path(output).stem().string() + "_images") : image_dir;
        } else if (const std::string image_dir = ce::value_as_string(values, "image-dir", ""); !image_dir.empty()) {
            image_prefix = image_dir;
        }

        ce::MarkdownOptions options;
        options.keep_images = keep_images;
        options.keep_links = keep_links;
        options.use_alt_text_for_images = use_alt_text;
        options.gfm = gfm;
        options.front_matter = front_matter;
        options.inline_toc = inline_toc;
        options.max_line_length = max_line_length;
        options.force_max_line_length = force_max_line_length;
        options.extra_css = std::move(extra_css);
        options.filter_css = std::move(filter_css);
        options.image_prefix = image_prefix;
        options.base_font_size_px = base_font_size;
        if (!debug_pipeline.empty()) {
            options.debug_styles_path = (std::filesystem::path(debug_pipeline) / "styles" / "documents.tsv").string();
        }

        ce::RenderedText rendered;
        if (markdown) {
            rendered = ce::MarkdownRenderer::render(book, options, log);
        } else {
            rendered = ce::PlainTextRenderer::render(book, options, log);
        }

        if (markdown && front_matter) {
            std::string front = "---\n";
            front += "title: " + yaml_quote(book.metadata.title) + "\n";
            if (!book.metadata.authors.empty()) {
                front += "authors:\n";
                for (const auto &author : book.metadata.authors) {
                    front += "  - " + yaml_quote(author.name) + "\n";
                }
            }
            if (!book.metadata.language.empty()) {
                front += "language: " + yaml_quote(book.metadata.language) + "\n";
            }
            if (!book.metadata.publisher.empty()) {
                front += "publisher: " + yaml_quote(book.metadata.publisher) + "\n";
            }
            if (!book.metadata.pubdate.empty()) {
                front += "date: " + yaml_quote(book.metadata.pubdate) + "\n";
            }
            if (!book.metadata.series.empty()) {
                front += "series: " + yaml_quote(book.metadata.series) + "\n";
            }
            front += "---\n\n";
            rendered.text = front + rendered.text;
        }
        if (!debug_pipeline.empty()) {
            dump_debug_output(debug_pipeline, rendered.text, markdown ? ".md" : ".txt");
        }

        log.progress(0.75, "Writing output...");
        std::vector<ce::OutputImage> images;
        if (output_ext == ".txtz" || output_is_markdown) {
            images = ce::collect_images(book, rendered.used_images, image_prefix);
        }
        std::string cover_relpath;
        for (const auto &image : images) {
            if (image.href == book.cover_href()) {
                cover_relpath = image.name;
                break;
            }
        }

        const std::string newline = ce::value_as_string(values, "newline", "system");
        const std::string encoding = ce::value_as_string(values, "txt-output-encoding", "utf-8");
        if (output_ext == ".txtz") {
            ce::TxtzOptions txtz_options;
            txtz_options.deterministic = ce::value_as_bool(values, "deterministic", false);
            txtz_options.newline = newline;
            txtz_options.encoding = encoding;
            const std::string metadata = ce::build_metadata_opf(book, formatting, cover_relpath);
            ce::write_txtz(output, rendered.text, images, metadata, txtz_options);
        } else if (output_is_markdown) {
            if (encoding != "utf-8" && encoding != "UTF-8") {
                ce::fail("Unsupported output encoding: " + encoding + " (only UTF-8 is implemented)");
            }
            ce::write_markdown_bundle(output, rendered.text, images, image_prefix, newline);
        } else {
            ce::write_text_file(output, rendered.text, encoding, newline);
            if (markdown && keep_images && !rendered.used_images.empty()) {
                log.warn("Image references were kept but not written for .txt output; use .txtz or .md");
            }
        }

        log.progress(1.0, "Output written to " + output);
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "ERROR: " << error.what() << '\n';
        return 1;
    }
}

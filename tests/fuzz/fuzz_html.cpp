#include <cstddef>
#include <cstdint>
#include <string_view>

#include "ce/css.hpp"
#include "ce/html.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size) {
    ce::HtmlDoc document;
    try {
        document.parse(std::string_view(reinterpret_cast<const char *>(data), size));
    } catch (...) {
        return 0;
    }
    try {
        ce::StyleResolver resolver(16.0);
        resolver.prepare(document);
        const auto body = document.body();
        if (body.valid()) {
            (void)resolver.compute(body, resolver.root_style());
        }
    } catch (...) {
    }
    return 0;
}

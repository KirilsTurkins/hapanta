#include "hir/location.hpp"

namespace hap {
std::string Span::location() const {
    if (file.empty() && site.value)
        return "site-" + std::to_string(site.value);
    return file + ":" + std::to_string(line) + ":" + std::to_string(column);
}

Rune scalar(std::string_view s, const Span& at) {
    if (s.empty())
        return {0, 0};
    const auto first = static_cast<unsigned char>(s[0]);
    if (first < 128) {
        if (first == 0)
            fail(at, "NUL in source");
        return {first, 1};
    }
    const size_t n = first < 0xc2 || first > 0xf4 ? 0 : first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
    if (!n || n > s.size())
        fail(at, "invalid UTF-8");
    char32_t c = first & (127u >> n);
    for (size_t i = 1; i < n; ++i) {
        const auto next = static_cast<unsigned char>(s[i]);
        if ((next & 0xc0) != 0x80)
            fail(at, "invalid UTF-8 continuation");
        c = (c << 6) | (next & 63);
    }
    if ((n == 3 && c < 0x800) || (n == 4 && c < 0x10000) || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
        fail(at, "invalid Unicode scalar");
    return {c, n};
}

bool verb_name(std::string_view text, const Span& at) {
    const auto c = scalar(text, at).cp;
    return (c >= 'A' && c <= 'Z') || c == U'∆' || (c >= 0xc0 && c <= 0xde && c != 0xd7) ||
           (c >= 0x391 && c <= 0x3ab) || (c >= 0x410 && c <= 0x42f);
}
} // namespace hap

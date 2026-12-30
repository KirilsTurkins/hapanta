#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

namespace hap {
inline constexpr bool valid_scalar(uint32_t cp) {
    return cp <= 0x10ffff && (cp < 0xd800 || cp > 0xdfff);
}

// Return -1 at the first offending sequence. A streaming decoder can
// retain its start offset across arbitrary read boundaries.
inline int32_t scalar_at(std::string_view s, size_t& pos) {
    if (pos >= s.size())
        return -1;
    auto c = static_cast<unsigned char>(s[pos]);
    if (c < 0x80) {
        ++pos;
        return c;
    }
    if (c < 0xc2 || c > 0xf4)
        return -1;
    const unsigned size = c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
    if (s.size() - pos < size)
        return -1;
    int32_t cp = c & (127 >> size);
    for (unsigned j = 1; j < size; ++j) {
        const auto next = static_cast<unsigned char>(s[pos + j]);
        if ((next & 0xc0) != 0x80)
            return -1;
        cp = (cp << 6) | (next & 63);
    }
    if ((size == 3 && cp < 0x800) || (size == 4 && cp < 0x10000) || !valid_scalar(static_cast<uint32_t>(cp)))
        return -1;
    pos += size;
    return cp;
}

inline uint32_t one_scalar(std::string_view input) {
    size_t i = 0;
    const auto cp = scalar_at(input, i);
    if (cp < 0 || i != input.size())
        throw std::invalid_argument("expected one Unicode scalar");
    return static_cast<uint32_t>(cp);
}

// The caller has validated the scalar and supplied room for four bytes.
inline unsigned write_scalar(uint32_t cp, uint8_t* out) {
    if (cp < 128) {
        out[0] = static_cast<uint8_t>(cp);
        return 1;
    }
    const auto n = cp < 0x800 ? 2u : cp < 0x10000 ? 3u : 4u;
    for (unsigned j = n - 1; j; --j) {
        out[j] = static_cast<uint8_t>(0x80 | (cp & 63));
        cp >>= 6;
    }
    out[0] = static_cast<uint8_t>((0xff << (8 - n)) | cp);
    return n;
}
inline std::string scalar_string(uint32_t cp) {
    if (!valid_scalar(cp))
        throw std::invalid_argument("invalid Unicode scalar");
    uint8_t bytes[4];
    auto size = write_scalar(cp, bytes);
    return {reinterpret_cast<const char*>(bytes), size};
}
} // namespace hap

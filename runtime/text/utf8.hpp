#pragma once

#include "common/unicode.hpp"

#include <bit>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <string_view>

namespace hap::rt {
using ::hap::scalar_at;
inline size_t invalid_utf8(std::string_view s) {
    // Scan complete ASCII words directly from the input. A word with
    // high bits transfers to the scalar decoder at the first such byte.
    static_assert(std::endian::native == std::endian::little);
    for (size_t i = 0; i < s.size();) {
        if (s.size() - i >= 8) {
            uint64_t word;
            std::memcpy(&word, s.data() + i, 8);
            word &= UINT64_C(0x8080808080808080);
            if (!word) {
                i += 8;
                continue;
            }
            i += std::countr_zero(word) / 8;
        }
        if (scalar_at(s, i) < 0)
            return i;
    }
    return s.npos;
}
inline size_t scalar_count(std::string_view s) {
    size_t n = 0;
    for (auto c : s)
        n += (c & 0xc0) != 0x80;
    return n;
}
} // namespace hap::rt

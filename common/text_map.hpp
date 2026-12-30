#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace hap {
// Lengths are separate so a length check does not need to touch the
// eight-byte pieces. All strings have explicit byte lengths, including
// the empty string and a string containing a single zero byte.
struct TextMap {
    static constexpr size_t width = 8;
    static constexpr size_t bytes = 256 * (1 + width);
    static constexpr uint8_t replay = 255;
    const char* data;
    uint8_t size(uint8_t x) const {
        return static_cast<uint8_t>(data[x]);
    }
    const char* value(uint8_t x) const {
        return data + 256 + width * x;
    }
    static bool valid(std::string_view table) {
        if (table.size() != bytes)
            return false;
        for (unsigned char n : table.substr(0, 256))
            if (n > width && n != replay)
                return false;
        return true;
    }
};
} // namespace hap

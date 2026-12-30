#pragma once
#include <cstdint>

namespace hap {
struct RowOutput {
    enum class Input : uint8_t { rows, text, bytes };
    Input input = Input::rows;
    bool bytes = false;
    unsigned split = 0, separator = 0; // zero omits the separator, otherwise byte + 1
    unsigned bias = 0, scale = 0;

    uint64_t encode() const {
        return bias | (uint64_t{scale} << 16) | (uint64_t(input) << 24) | (uint64_t(bytes) << 26) |
               (uint64_t{split} << 27) | (uint64_t{separator} << 35);
    }
    static RowOutput read(uint64_t u) {
        return {Input((u >> 24) & 3),    bool((u >> 26) & 1), unsigned(u >> 27) & 255,
                unsigned(u >> 35) & 255, unsigned(u) & 65535, unsigned(u >> 16) & 255};
    }
};
} // namespace hap

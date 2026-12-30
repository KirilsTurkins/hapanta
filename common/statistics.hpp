#pragma once
#include <cstdint>

namespace hap {
// Ordinary input descriptors start with the argument number (2 or 3).
// The compiler can reuse the preceding validated source and specify only
// the offset of another row in that same immutable input.
inline constexpr char repeat_plane = 1;

// A plan may accept a smaller physical input. The ordinary dword
// entry is always available when a column or a bound does not fit.
enum class StatisticsFormat : uint8_t { native, byte_products, byte_selection, word_squares };
// Crosses the generated Win64 leaf boundary. Offsets in emitted code
// are derived with offsetof, independent of the runtime value layout.
struct StatisticsFrame {
    uint64_t stride;
    int64_t parameter;
    uint64_t input_bits, term_bits;
    int32_t constants[8];
    int32_t tail[8];
    int32_t first[8];
    int64_t scalar[16];
    uint32_t upper[3];
    uint32_t packed; // checked compact inputs and a byte mask in tail
};
struct StatisticsShape {
    unsigned rank = 0, rows = 0, columns = 0, planes = 0, constants = 0;
    bool parameter = false, exact = false, previous = false;
    uint64_t encode() const {
        return rank | (uint64_t(rows) << 2) | (uint64_t(columns) << 10) | (uint64_t(planes) << 18) |
               (uint64_t(constants) << 22) | (uint64_t(parameter) << 26) | (uint64_t(exact) << 27) |
               (uint64_t(previous) << 28);
    }
    static StatisticsShape read(uint64_t u) {
        return {unsigned(u & 3),        unsigned(u >> 2) & 255, unsigned(u >> 10) & 255,
                unsigned(u >> 18) & 15, unsigned(u >> 22) & 15, bool((u >> 26) & 1),
                bool((u >> 27) & 1),    bool((u >> 28) & 1)};
    }
};
} // namespace hap

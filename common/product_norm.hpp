#pragma once
#include <hapanta/detail/calling.h>

#include <cstddef>
#include <cstdint>

namespace hap::norm {
// Both schedules use contiguous panels and a private zero border.
// Tiles multiply A and B. The Gram schedule pairs rows of Aᵀ and B.
enum class Layout : uint64_t { tiles, gram };
struct Frame {
    const double* left;
    const double* right;
    int16_t* a;
    int16_t* b;
    size_t rows, depth, columns;
    Layout layout;
};
using Code = uint64_t (HAPANTA_CALL *)(const Frame*);
inline constexpr uint64_t declined = UINT64_MAX;
inline constexpr size_t max_cells = size_t(1) << 23;
inline constexpr uint64_t as_integer = 1;
inline constexpr size_t max_panel_cells = size_t(1) << 22;
// Compare work before building the panels. The Gram dots widen signed
// products and the left input needs a transpose, so require a margin
// over the tile count. All three arguments are bounded by max_cells.
constexpr bool use_gram(size_t m, size_t k, size_t n) {
    return m >= 16 && n >= 16 && k && 6 * (k + 1) * (m + n) <= m * n;
}
static_assert(max_cells * uint64_t(INT16_MAX) * INT16_MAX < (uint64_t(1) << 53));
} // namespace hap::norm

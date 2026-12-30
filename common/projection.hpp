#pragma once

#include <cstddef>

namespace hap::projection {
// A one-element row sum is an identity. Pointwise rows up to a
// cache line can be joined in scratch space when both projections
// are regular. Dynamic lengths make the choice at the call site.
inline constexpr size_t short_bytes = 64;
inline constexpr size_t tile_bytes = 2048;

inline bool candidate(size_t span, size_t bytes, bool rows) {
    return rows ? span == 1 : span <= short_bytes / bytes;
}
} // namespace hap::projection

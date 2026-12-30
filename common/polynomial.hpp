#pragma once

#include <array>
#include <cstdint>

namespace hap {
// ABI for exact sums over 0 .. n-1. Coefficients in ascending degree.
// The object may place these bytes at an unaligned address in .rdata.
inline constexpr unsigned series_limit = 16;
using Cubic = std::array<int64_t, 4>;
static_assert(sizeof(Cubic) == 32);
} // namespace hap

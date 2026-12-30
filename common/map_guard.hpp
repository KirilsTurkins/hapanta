#pragma once
#include <cstdint>

namespace hap::guard {
// Quiet NaNs label lanes for scalar replay inside a private result.
// Matching real results have exactly the same replay semantics.
inline constexpr uint32_t single = 0x7fc00000u;
inline constexpr uint64_t wide = 0x7ff8000000000000ull;
} // namespace hap::guard

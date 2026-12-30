#pragma once
#include <cstdint>

namespace hap::rt {
// First argument of a bounded i32 sum. Width is the physical size
// of one lane. The logical values and overflow rules are always i32.
struct ReductionInput {
    uint32_t upper;
    uint32_t width;
};
} // namespace hap::rt

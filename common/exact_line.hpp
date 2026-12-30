#pragma once
#include <hapanta/detail/calling.h>
#include <cstddef>

namespace hap::line {
// Both columns of a contraction are contiguous. The right column is
// the only input for a sum. The scalar driver handles incomplete groups.
struct Frame {
    const void* right;
    const void* left;
    size_t count;
    size_t width;
    double right_scale;
    double left_scale;
};
struct Partial {
    double sum[4];
    double right_peak[4];
    double left_peak[4];
};
using Code = bool (HAPANTA_CALL *)(const Frame*, Partial*);
} // namespace hap::line

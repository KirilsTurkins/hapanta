#pragma once

#include "common/shape.hpp"

#include <span>

namespace hap::contraction_plan {
inline constexpr size_t rows = 3;
inline constexpr size_t columns = 4;
inline constexpr size_t exact_terms = 4;

// Saturate at the minimum of interest. Unknown extents still permit
// the guarded path and are resolved at the actual call.
inline bool possible(std::span<const Axis> axes, size_t minimum) {
    size_t cells = 1;
    for (const auto& axis : axes) {
        if (axis.length == 0)
            return false;
        if (cells < minimum)
            cells = axis.length >= minimum ? minimum : cells * axis.length;
    }
    return cells >= minimum;
}
inline bool bounded(std::span<const Axis> a, std::span<const Axis> b, bool exact) {
    if (a.empty() || b.empty())
        return false;
    const auto length = exact ? exact_terms : size_t{1};
    return a.back().length >= length && b.front().length >= length && possible(a.first(a.size() - 1), rows) &&
           possible(b.subspan(1), columns);
}
} // namespace hap::contraction_plan

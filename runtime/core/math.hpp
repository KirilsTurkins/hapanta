#pragma once

#include "core/value.hpp"

#include <algorithm>
#include <cmath>

namespace hap::rt {
enum class Math {
    add,
    sub,
    mul,
    div,
    min,
    max,
    residue,
    factorial,
    choose,
    power,
    logbase,
    negate,
    sign,
    reciprocal,
    absolute,
    root,
    floor,
    ceiling,
    exp,
    log,
    equal,
    ne,
    lt,
    le,
    gt,
    ge,
    land,
    lor,
    lxor,
    lnot,
    band,
    bor,
    bxor,
    bnot
};
// Match scalar and reduction semantics for signed zeros and NaNs.
template <class T> T extreme(Math op, T a, T b) {
    if (std::isnan(a) || std::isnan(b))
        return std::numeric_limits<T>::quiet_NaN();
    if (a == 0 && b == 0) {
        const bool negative =
            op == Math::min ? std::signbit(a) || std::signbit(b) : std::signbit(a) && std::signbit(b);
        return negative ? -T(0) : T(0);
    }
    return op == Math::min ? std::min(a, b) : std::max(a, b);
}
Kind result_kind(Math op, Kind a, Kind b);
Exact number_op(Math op, const Exact& a, const Exact& b);
int32_t checked_i32(Math op, int32_t x, int32_t y);
V math(Math op, P a, const V& b, Site site);
V identity(Math op, Kind k);
int compare_at(const V& a, size_t i, const V& b, size_t j);
} // namespace hap::rt

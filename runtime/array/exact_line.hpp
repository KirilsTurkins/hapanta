#pragma once
#include "common/exact_line.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <optional>
#include <span>

namespace hap::rt::lines {
inline constexpr uint64_t exact_limit = uint64_t{1} << 53;
inline double power(int exponent) {
    return std::bit_cast<double>(uint64_t(1023 + exponent) << 52);
}

// Each sample suggests a binary scale. It is only a prediction. The
// native body must separately establish integrality and a magnitude
// bound for every scaled input, including the sampled positions.
struct Scale {
    int shift = 0;
    double peak = 0;
    bool observe(double value) {
        const auto magnitude = std::bit_cast<uint64_t>(value) & (UINT64_MAX >> 1);
        if (!magnitude)
            return true;
        constexpr uint64_t implicit = uint64_t{1} << 52;
        const int exponent = int(magnitude >> 52);
        if (!exponent || exponent > 1023 + 53)
            return false;
        const int trailing = std::countr_zero(magnitude | implicit);
        shift = std::max(shift, 1023 + 52 - exponent - trailing);
        peak = std::max(peak, std::bit_cast<double>(magnitude));
        return shift <= 1022;
    }
};

// The certificate covers all partial sums and products, including
// terms of opposite sign. Check by integer division to avoid rounding
// a rejected bound down onto the last consecutive binary64 integer.
inline bool fits(double a, double b, size_t count) {
    if (!(a <= double(exact_limit) && b <= double(exact_limit)))
        return false;
    return a >= 1 && b >= 1 && uint64_t(a) <= (exact_limit / count) / uint64_t(b);
}

template <class T> std::optional<T> attempt(std::span<const T> x, std::span<const T> y, line::Code body) {
    const auto n = y.size();
    if (!body || n < 64 || n > exact_limit)
        return {};
    const bool dot = !x.empty();
    // Include the scalar tail in this small sample. Multiplication by
    // the selected positive power of two cannot erase a nonzero cell.
    const size_t bulk = n & ~size_t{3};
    Scale a, b;
    if (!dot)
        b.peak = 1;
    auto sample = [&](size_t i) { return a.observe(y[i]) && (!dot || b.observe(x[i])); };
    for (size_t i = 0; i < 8; ++i)
        if (!sample(i))
            return {};
    for (size_t i = bulk; i < n; ++i)
        if (!sample(i))
            return {};
    const int shift = a.shift + b.shift;
    if (shift > 1022)
        return {};
    const line::Frame args{y.data(), x.data(), bulk, sizeof(T), power(a.shift), power(b.shift)};
    double right = a.peak * args.right_scale, left = b.peak * args.left_scale;
    if (right && left && !fits(right, left, n))
        return {};
    line::Partial result;
    if (!body(&args, &result))
        return {};
    for (unsigned j = 0; j < 4; ++j) {
        right = std::max(right, result.right_peak[j]);
        if (dot)
            left = std::max(left, result.left_peak[j]);
    }
    if (!fits(right, left, n))
        return {};
    double sum = (result.sum[0] + result.sum[1]) + (result.sum[2] + result.sum[3]);
    for (size_t i = bulk; i < n; ++i) {
        const double term = y[i] * args.right_scale;
        sum += dot ? term * (x[i] * args.left_scale) : term;
    }
    // A zero needs the language's all-negative-zeros rule. For all
    // nonzero sums the inverse scale is normal and exact, so the final
    // conversion to T is the only possible rounding.
    if (!sum)
        return {};
    return T(sum * power(-shift));
}
} // namespace hap::rt::lines

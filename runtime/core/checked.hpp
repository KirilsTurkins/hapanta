#pragma once
#include "core/fixed.hpp"
#include "core/math.hpp"

#include <bit>
#include "core/wide.hpp"
#include <limits>

namespace hap::rt {
// This is also the scalar reference for machine-width kernels. Never
// execute an overflowing signed expression before checking its range.
template <class T> [[noreturn]] void fixed_overflow() {
    if constexpr (std::is_same_v<T, int32_t>)
        throw std::overflow_error("i32 overflow");
    else if constexpr (std::is_same_v<T, int64_t>)
        throw std::overflow_error("integer out of range");
    else if constexpr (std::is_same_v<T, uint64_t>)
        throw std::overflow_error("expected a nonnegative machine integer");
    else
        throw std::overflow_error("fixed integer overflow");
}
template <class T> T checked_fixed(Math op, T a, T b) {
    using M = Math;
    using L = std::numeric_limits<T>;
    switch (op) {
    case M::band:
        return static_cast<T>(a & b);
    case M::bor:
        return static_cast<T>(a | b);
    case M::bxor:
        return static_cast<T>(a ^ b);
    case M::bnot:
        return static_cast<T>(~b);
    case M::min:
        return std::min(a, b);
    case M::max:
        return std::max(a, b);
    case M::floor:
    case M::ceiling:
        return b;
    case M::absolute:
        if constexpr (std::is_unsigned_v<T>)
            return b;
        else if (b >= 0)
            return b;
        [[fallthrough]];
    case M::negate:
        if constexpr (std::is_signed_v<T>) {
            if (b == L::min())
                fixed_overflow<T>();
            return static_cast<T>(-b);
        } else {
            if (b)
                throw std::overflow_error("expected a nonnegative machine integer");
            return 0;
        }
    case M::sign:
        if constexpr (std::is_unsigned_v<T>)
            return static_cast<T>(b != 0);
        else
            return static_cast<T>((b > 0) - (b < 0));
    case M::add:
    case M::sub:
    case M::mul:
        break;
    default:
        throw std::invalid_argument("invalid fixed integer operation");
    }
    if constexpr (sizeof(T) < 8) {
        using Wide = std::conditional_t<std::is_signed_v<T>, int64_t, uint64_t>;
        const Wide x = a, y = b;
        if constexpr (std::is_unsigned_v<T>) {
            if (op == M::sub && x < y)
                throw std::overflow_error("expected a nonnegative machine integer");
        }
        const Wide value = op == M::add ? x + y : op == M::sub ? x - y : x * y;
        if (!std::in_range<T>(value))
            fixed_overflow<T>();
        return static_cast<T>(value);
    } else if constexpr (std::is_unsigned_v<T>) {
        if (op == M::add) {
            if (a > L::max() - b)
                fixed_overflow<T>();
            return a + b;
        }
        if (op == M::sub) {
            if (a < b)
                fixed_overflow<T>();
            return a - b;
        }
        uint64_t high;
        auto low = wide::multiply(a, b, &high);
        if (high)
            fixed_overflow<T>();
        return low;
    } else {
        if (op == M::mul) {
            int64_t high;
            auto low = wide::signed_multiply(a, b, &high);
            if (high != (low < 0 ? -1 : 0))
                fixed_overflow<T>();
            return low;
        }
        const auto x = static_cast<uint64_t>(a), y = static_cast<uint64_t>(b);
        const auto z = op == M::add ? x + y : x - y;
        const auto bad = (op == M::add ? ~(x ^ y) : x ^ y) & (x ^ z);
        if (bad >> 63)
            fixed_overflow<T>();
        return std::bit_cast<T>(z);
    }
}
} // namespace hap::rt

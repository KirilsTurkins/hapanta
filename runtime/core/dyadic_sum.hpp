#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <bit>
#include <cstdint>
#include "core/wide.hpp"
#include <limits>
#include <type_traits>

namespace hap::rt {
// A finite IEEE value is an integer times the smallest subnormal.
// A product therefore has quantum 2^(2*minimum). Leave one size_t
// worth of carry above the largest possible product in each sign bank.
template <class T> class DyadicSum {
    static_assert(std::is_same_v<T, float> || std::is_same_v<T, double>);
    using Bits = std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t>;
    using Format = std::numeric_limits<T>;
    static constexpr int fraction = Format::digits - 1;
    static constexpr int minimum = Format::min_exponent - Format::digits;
    static constexpr int bits = 2 * (Format::max_exponent - minimum) + std::numeric_limits<size_t>::digits;
    static constexpr Bits sign = Bits{1} << (8 * sizeof(T) - 1);
    static constexpr Bits hidden = Bits{1} << fraction;
    static constexpr Bits infinity = (sign - 1) & ~(hidden - 1);
    using Bank = std::array<uint64_t, (bits + 63) / 64>;
    Bank banks[2]{};
    bool positive_infinity = false, negative_infinity = false, invalid = false;
    bool negative_zero = true, seen = false;

    struct Part {
        Bits raw;
        explicit Part(T x) : raw(std::bit_cast<Bits>(x)) {}
        bool negative() const {
            return (raw & sign) != 0;
        }
        Bits magnitude() const {
            return raw & ~sign;
        }
        unsigned scale() const {
            const auto e = unsigned(magnitude() >> fraction);
            return e ? e - 1 : 0;
        }
        uint64_t mantissa() const {
            auto word = magnitude();
            return (word & (hidden - 1)) | (word >= hidden ? hidden : Bits{0});
        }
    };
    void special(bool neg, bool nan) {
        if (nan)
            invalid = true;
        else if (neg)
            negative_infinity = true;
        else
            positive_infinity = true;
    }
    void insert(bool neg, uint64_t low, uint64_t high, unsigned position) {
        seen = true;
        if (!neg || low || high)
            negative_zero = false;
        if (!(low | high))
            return;
        auto& dst = banks[neg];
        auto index = position / 64, sh = position % 64;
        uint64_t top = 0;
        if (sh) {
            top = high >> (64 - sh);
            high = (high << sh) | (low >> (64 - sh));
            low <<= sh;
        }
        auto carry = wide::add(0, dst[index], low, &dst[index]);
        ++index;
        carry = wide::add(carry, dst[index], high, &dst[index]);
        ++index;
        if (top || carry) {
            carry = wide::add(carry, dst[index], top, &dst[index]);
            while (carry) {
                ++index;
                carry = wide::add(carry, dst[index], 0, &dst[index]);
            }
        }
    }
    static bool sticky(const Bank& data, unsigned below) {
        unsigned i = 0;
        for (; i < below / 64; ++i)
            if (data[i])
                return true;
        return (data[i] & ((uint64_t{1} << (below % 64)) - 1)) != 0;
    }
    // Read the leading significand plus guard and sticky information
    // directly from the integer. No intermediate float is constructed.
    static T rounded(const Bank& data, size_t last, Bits polarity) {
        const auto top = int(last * 64) + 63 - std::countl_zero(data[last]);
        const auto discard = unsigned(std::max(-minimum, top - fraction));
        const auto offset = discard / 64, shift = discard % 64;
        uint64_t significand = data[offset] >> shift;
        if (shift && offset + 1 < data.size())
            significand |= data[offset + 1] << (64 - shift);
        const auto guard = discard - 1;
        if ((data[guard / 64] >> (guard % 64)) & 1)
            significand += unsigned((significand & 1) || sticky(data, guard));
        // For a normal number the hidden bit adds one to the biased
        // exponent. A rounding carry propagates through that same bit.
        const auto scale = discard - unsigned(-minimum);
        const auto word = significand + uint64_t(scale) * hidden;
        return std::bit_cast<T>(Bits(polarity | Bits(std::min<uint64_t>(word, infinity))));
    }

  public:
    void add(T value) {
        Part x(value);
        if (x.magnitude() >= infinity)
            special(x.negative(), x.magnitude() != infinity);
        else
            insert(x.negative(), x.mantissa(), 0, x.scale() + unsigned(-minimum));
    }
    void product(T a, T b) {
        Part x(a), y(b);
        auto negative = x.negative() != y.negative();
        if (x.magnitude() >= infinity || y.magnitude() >= infinity) {
            special(negative,
                    x.magnitude() > infinity || y.magnitude() > infinity || !x.magnitude() || !y.magnitude());
            return;
        }
        uint64_t high = 0;
        const auto low = wide::multiply(x.mantissa(), y.mantissa(), &high);
        insert(negative, low, high, x.scale() + y.scale());
    }
    T finish() {
        if (invalid || (positive_infinity && negative_infinity))
            return Format::quiet_NaN();
        if (positive_infinity)
            return Format::infinity();
        if (negative_infinity)
            return -Format::infinity();
        size_t used = banks[0].size();
        while (used && banks[0][used - 1] == banks[1][used - 1])
            --used;
        if (!used)
            return seen && negative_zero ? -T{0} : T{0};
        const bool neg = banks[1][used - 1] > banks[0][used - 1];
        auto& magnitude = banks[neg];
        const auto& subtrahend = banks[!neg];
        unsigned char borrow = 0;
        for (size_t i = 0; i < used; ++i)
            borrow = wide::subtract(borrow, magnitude[i], subtrahend[i], &magnitude[i]);
        // Equal high words cancel completely. Remove them before
        // extracting a significand which may straddle a word boundary.
        for (size_t i = used; i < magnitude.size(); ++i)
            magnitude[i] = 0;
        while (!magnitude[used - 1])
            --used;
        return rounded(magnitude, used - 1, neg ? sign : Bits{0});
    }
};
} // namespace hap::rt

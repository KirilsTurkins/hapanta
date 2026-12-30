#pragma once

#include <compare>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace hap::rt {
// Sign and magnitude. The low two base-2^32 digits need no allocation.
// Large values use little-endian digits in high, with no trailing zero.
class Integer {
    friend class ExactSum;
    friend struct Exact;
    static void divide_words(const Integer&, const Integer&, Integer&, Integer&);
    static Integer wide_product(const Integer&, const Integer&);
    // Only the two decoders grow a number incrementally. They keep
    // spare capacity locally, never in every scalar of a dense array.
    void append_group(uint64_t factor, uint64_t group, size_t& capacity);
    void allocate_high(size_t count);
    void copy_high(const Integer& x, size_t capacity);
    uint64_t low = 0;
    // The byte size of a uint32_t array already bounds its digit count
    // below the sign bit. Keep all 64 bits of the inline magnitude.
    uint64_t negative : 1 = 0;
    uint64_t used : 63 = 0;
    std::unique_ptr<uint32_t[]> high;
    size_t length() const;
    uint32_t digit(size_t i) const;
    void put(size_t i, uint32_t x);
    void trim();
    static int compare(const Integer&, const Integer&);
    static Integer words(uint64_t low, uint64_t middle, uint64_t top);
    static Integer plus(const Integer&, const Integer&);
    static Integer minus(const Integer&, const Integer&);
    uint64_t divide_word(uint64_t);

  public:
    Integer() = default;
    Integer(int64_t n);
    Integer(const Integer& x) : low(x.low), negative(x.negative) {
        if (x.used)
            copy_high(x, x.used);
    }
    Integer(Integer&& x) noexcept
        : low(x.low), negative(x.negative), used(x.used), high(std::move(x.high)) {
        x.used = 0;
        x.negative = false;
        x.low = 0;
    }
    Integer& operator=(Integer x) noexcept {
        low = x.low;
        used = x.used;
        negative = x.negative;
        high = std::move(x.high);
        return *this;
    }
    static Integer natural(uint64_t n);
    static Integer parse(std::string_view);
    static bool decode_bytes(std::string_view digits, unsigned base, unsigned offset, Integer& result);
    bool fits_unsigned(uint64_t& value) const {
        if (used || negative)
            return false;
        value = low;
        return true;
    }
    bool zero() const {
        return !low && !used;
    }
    bool neg() const {
        return negative;
    }
    bool one() const {
        return low == 1 && !used && !negative;
    }
    size_t bits() const;
    uint64_t extract(size_t offset, unsigned count) const;
    bool small_operand(int64_t& value) const {
        if (used || low > uint64_t{INT32_MAX} + unsigned(negative))
            return false;
        value = negative ? -static_cast<int64_t>(low) : static_cast<int64_t>(low);
        return true;
    }
    bool fits_signed(int64_t& value) const {
        if (used || low > uint64_t{INT64_MAX} + unsigned(negative))
            return false;
        if (low > uint64_t{INT64_MAX})
            value = INT64_MIN;
        else
            value = negative ? -static_cast<int64_t>(low) : static_cast<int64_t>(low);
        return true;
    }
    int64_t signed64() const;
    uint64_t unsigned64() const;
    size_t hash() const noexcept {
        size_t h = negative ? ~low : low;
        for (size_t i = 0; i < used; ++i)
            h = h * 16777619u + high[i];
        return h;
    }
    std::string str() const;
    Integer abs() const;
    Integer operator-() const;
    friend bool operator==(const Integer& x, const Integer& y) {
        return x.low == y.low && x.negative == y.negative && x.used == y.used &&
               (!x.used || compare(x, y) == 0);
    }
    friend std::strong_ordering operator<=>(const Integer&, const Integer&);
    friend Integer operator+(const Integer&, const Integer&);
    friend Integer operator-(const Integer&, const Integer&);
    friend Integer operator*(const Integer&, const Integer&);
    friend std::pair<Integer, Integer> divide(const Integer&, const Integer&);
    friend Integer common_factor(const Integer&, const Integer&);
};

struct Exact {
    Integer n, d = 1;
    Exact() = default;
    Exact(int64_t x) : n(x) {}
    Exact(Integer i) : n(std::move(i)) {}
    Exact(Integer a, Integer b);
    static Exact parse(std::string_view);
    std::string str() const;
    Exact operator-() const {
        Exact x(-n);
        x.d = d;
        return x;
    }
    friend bool operator==(const Exact&, const Exact&) = default;
    friend std::strong_ordering operator<=>(const Exact&, const Exact&);
    friend Exact operator+(const Exact&, const Exact&);
    friend Exact operator-(const Exact&, const Exact&);
    friend Exact operator*(const Exact&, const Exact&);
    friend Exact operator/(const Exact&, const Exact&);
};
Exact power(Exact base, uint64_t exponent);
Integer factorial(uint64_t n);
Integer binomial(uint64_t n, uint64_t k);
} // namespace hap::rt

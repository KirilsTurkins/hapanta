#pragma once
#include <hapanta/detail/sha2.hpp>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace hap::rt::lib::asymmetric {
using Octets = std::span<const uint8_t>;

// Fixed storage for secret intermediates. Limbs are little endian, protocol
// encodings are big endian. Only the public key size determines loop bounds.
template <size_t N> struct Integer {
    std::array<uint32_t, N> limbs{};
    constexpr ~Integer() {
        if (!std::is_constant_evaluated())
            digest_impl::erase(limbs.data(), sizeof(limbs));
    }
    constexpr uint32_t& operator[](size_t i) {
        return limbs[i];
    }
    constexpr uint32_t operator[](size_t i) const {
        return limbs[i];
    }
    constexpr uint32_t bit(size_t i) const {
        return ((*this)[i / 32] >> (i % 32)) & 1;
    }
    static constexpr Integer small(uint32_t n) {
        Integer v;
        v[0] = n;
        return v;
    }
    static constexpr Integer read(Octets bytes) {
        assert(bytes.size() <= 4 * N);
        Integer v;
        for (size_t i = 0; i < bytes.size(); ++i)
            v[i / 4] |= uint32_t(bytes[bytes.size() - i - 1]) << (8 * (i % 4));
        return v;
    }
    constexpr void write(std::span<uint8_t> bytes) const {
        assert(bytes.size() <= 4 * N);
        for (size_t i = 0; i < bytes.size(); ++i)
            bytes[bytes.size() - i - 1] = static_cast<uint8_t>((*this)[i / 4] >> (8 * (i % 4)));
    }
    static consteval Integer hex(std::string_view s) {
        if (s.size() > 8 * N)
            throw "field constant too long";
        Integer v;
        for (size_t i = 0; i < s.size(); ++i) {
            char c = s[s.size() - 1 - i];
            uint32_t n;
            if (c >= '0' && c <= '9')
                n = c - '0';
            else if (c >= 'A' && c <= 'F')
                n = c - 'A' + 10;
            else
                throw "bad field constant";
            v[i / 8] |= n << (4 * (i % 8));
        }
        return v;
    }
    constexpr uint32_t same(const Integer& other) const {
        uint32_t d = 0;
        for (size_t i = 0; i < N; ++i)
            d |= limbs[i] ^ other[i];
        return 1 ^ ((d | (0u - d)) >> 31);
    }
    constexpr uint32_t zero() const {
        return same({});
    }
    // Select 'yes' for bit 1 and 'no' for bit 0, without a secret index.
    static constexpr Integer choose(uint32_t bit, const Integer& yes, const Integer& no) {
        const auto mask = 0u - bit;
        Integer out;
        for (size_t i = 0; i < N; ++i)
            out[i] = (yes[i] & mask) | (no[i] & ~mask);
        return out;
    }
    static constexpr uint32_t subtract(Integer& result, const Integer& a, const Integer& b,
                                       size_t count = N) {
        uint64_t borrow = 0;
        for (size_t i = 0; i < count; ++i) {
            const uint64_t d = uint64_t(a[i]) - b[i] - borrow;
            result[i] = static_cast<uint32_t>(d);
            borrow = d >> 63;
        }
        return static_cast<uint32_t>(borrow);
    }
    constexpr uint32_t below(const Integer& other) const {
        Integer scratch;
        return subtract(scratch, *this, other);
    }
};

// Residues for odd moduli. R = 2^(32 * words). The extra word of a sum
// or product is retained until the conditional subtraction.
template <size_t N> class Montgomery {
  public:
    using Value = Integer<N>;
    const Value modulus;

  private:
    const size_t words;
    uint32_t factor;
    Value rr;

  public:
    Value one;
    constexpr explicit Montgomery(const Value& m, size_t width = N) : modulus(m), words(width), factor(1) {
        assert(width && width <= N && (m[0] & 1));
        for (unsigned i = 0; i < 5; ++i)
            factor *= 2u - m[0] * factor;
        factor = 0u - factor;
        one = Value::small(1);
        for (size_t i = 0; i < 32 * words; ++i)
            one = add(one, one);
        rr = one;
        for (size_t i = 0; i < 32 * words; ++i)
            rr = add(rr, rr);
    }

    // Precondition: high * R + a < 2 * modulus.
    constexpr Value reduce(const Value& a, uint32_t high = 0) const {
        Value d;
        const uint32_t borrow = Value::subtract(d, a, modulus, words);
        return Value::choose(high | (borrow ^ 1u), d, a);
    }
    constexpr Value add(const Value& a, const Value& b) const {
        Value s;
        uint64_t carry = 0;
        for (size_t i = 0; i < words; ++i) {
            const uint64_t t = uint64_t(a[i]) + b[i] + carry;
            s[i] = static_cast<uint32_t>(t);
            carry = t >> 32;
        }
        return reduce(s, static_cast<uint32_t>(carry));
    }
    constexpr Value sub(const Value& a, const Value& b) const {
        Value d;
        uint32_t mask = 0u - Value::subtract(d, a, b, words);
        uint64_t carry = 0;
        for (size_t i = 0; i < words; ++i) {
            const uint64_t t = uint64_t(d[i]) + (modulus[i] & mask) + carry;
            d[i] = static_cast<uint32_t>(t);
            carry = t >> 32;
        }
        return d;
    }
    // Integrated operand scanning. Cancel exactly one low limb per
    // iteration and shift the accumulator down by that word.
    constexpr Value mul(const Value& a, const Value& b) const {
        Value t;
        uint32_t high = 0;
        for (size_t i = 0; i < words; ++i) {
            uint64_t carry = 0;
            for (size_t j = 0; j < words; ++j) {
                const uint64_t u = uint64_t(a[j]) * b[i] + t[j] + carry;
                t[j] = static_cast<uint32_t>(u);
                carry = u >> 32;
            }
            const uint64_t top = high + carry;
            const uint32_t q = t[0] * factor;
            carry = (uint64_t(q) * modulus[0] + t[0]) >> 32;
            for (size_t j = 1; j < words; ++j) {
                const uint64_t u = uint64_t(q) * modulus[j] + t[j] + carry;
                t[j - 1] = static_cast<uint32_t>(u);
                carry = u >> 32;
            }
            t[words - 1] = static_cast<uint32_t>(top + carry);
            high = static_cast<uint32_t>((top + carry) >> 32);
        }
        return reduce(t, high);
    }
    constexpr Value encode(const Value& x) const {
        return mul(x, rr);
    }
    constexpr Value decode(const Value& x) const {
        return mul(x, Value::small(1));
    }
    constexpr Value square(const Value& x) const {
        return mul(x, x);
    }
    template <size_t K> constexpr Value power(const Value& x, const Integer<K>& exponent, size_t bits) const {
        Value out = one;
        for (size_t i = bits; i > 0; --i) {
            Value y = square(out);
            out = Value::choose(exponent.bit(i - 1), mul(y, x), y);
        }
        return out;
    }
    // Only for the nonzero elements of prime fields used by the curves.
    constexpr Value inverse_prime(const Value& x) const {
        Value exponent;
        Value::subtract(exponent, modulus, Value::small(2));
        return power(x, exponent, 32 * words);
    }
};
} // namespace hap::rt::lib::asymmetric

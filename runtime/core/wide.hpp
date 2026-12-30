#pragma once

#include <cstdint>
#ifdef _MSC_VER
#include <intrin.h>
#endif

namespace hap::rt::wide {
// Exact arithmetic uses 64-bit limbs on both targets. Give the
// optimizer the carry and high product without using signed overflow.
inline uint64_t multiply(uint64_t a, uint64_t b, uint64_t* high) {
#ifdef _MSC_VER
    return _umul128(a, b, high);
#else
    const auto product = static_cast<unsigned __int128>(a) * b;
    *high = static_cast<uint64_t>(product >> 64);
    return static_cast<uint64_t>(product);
#endif
}
inline int64_t signed_multiply(int64_t a, int64_t b, int64_t* high) {
#ifdef _MSC_VER
    return _mul128(a, b, high);
#else
    const auto product = static_cast<__int128>(a) * b;
    *high = static_cast<int64_t>(product >> 64);
    return static_cast<int64_t>(product);
#endif
}
inline uint64_t divide(uint64_t high, uint64_t low, uint64_t divisor, uint64_t* remainder) {
#ifdef _MSC_VER
    return _udiv128(high, low, divisor, remainder);
#else
    const auto value = (static_cast<unsigned __int128>(high) << 64) | low;
    *remainder = static_cast<uint64_t>(value % divisor);
    return static_cast<uint64_t>(value / divisor);
#endif
}
inline unsigned char add(unsigned char carry, uint64_t a, uint64_t b, uint64_t* result) {
#ifdef _MSC_VER
    return _addcarry_u64(carry, a, b, result);
#else
    const auto sum = static_cast<unsigned __int128>(a) + b + carry;
    *result = static_cast<uint64_t>(sum);
    return static_cast<unsigned char>(sum >> 64);
#endif
}
inline unsigned char subtract(unsigned char borrow, uint64_t a, uint64_t b, uint64_t* result) {
#ifdef _MSC_VER
    return _subborrow_u64(borrow, a, b, result);
#else
    const auto sub = static_cast<unsigned __int128>(b) + borrow;
    *result = a - static_cast<uint64_t>(sub);
    return a < sub;
#endif
}
} // namespace hap::rt::wide

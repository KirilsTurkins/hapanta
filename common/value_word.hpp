#pragma once
#include <hapanta/detail/calling.h>

#include "common/handle.hpp"
#include <bit>
#include <cstdint>

// Generated equations use the host calling convention. Zero means
// resume the ordinary equation. No encoded value crosses a public ABI.
namespace hap::rt::transient {
using Word = uintptr_t;
struct Space;
using Method = Word (*)(Word env, Word left, Word right, Space* space);

static_assert(sizeof(Word) == 8 && alignof(V) >= 8);
inline constexpr Word mask = 7, object_tag = 1, number_tag = 2, byte_tag = 3, fixed_tag = 5;
inline constexpr Word no = 4, yes = 12, nothing = 20, form_tag = 28;
inline constexpr Word wildcard = 6, index_tag = 7;
constexpr Word truth_word(bool x) {
    return x ? yes : no;
}
constexpr Word number_word(int64_t x) {
    constexpr auto bound = int64_t{1} << 60;
    return x >= -bound && x < bound ? (Word(x) << 3) | number_tag : 0;
}
constexpr Word fixed_word(int64_t x) {
    return number_word(x) ? (Word(x) << 3) | fixed_tag : 0;
}
constexpr int64_t number_value(Word x) {
    return std::bit_cast<int64_t>(x) >> 3;
}
constexpr Word byte_word(uint8_t x) {
    return (Word(x) << 3) | byte_tag;
}
constexpr Word index_word(uint32_t x) {
    return (Word(x) << 3) | index_tag;
}
// A u32 index leaves the high bit clear. Set it for u64 values that
// fit the remaining sixty bits. Larger values retain their full handle.
inline constexpr Word wide_bit = Word{1} << 63;
constexpr Word wide_word(uint64_t x) {
    return x < (wide_bit >> 3) ? wide_bit | (Word(x) << 3) | index_tag : 0;
}
constexpr int64_t index_number(Word x) {
    return static_cast<int64_t>((x & ~wide_bit) >> 3);
}
// The low tag distinguishes signed integer layouts. The two unsigned
// widths share an index tag and also need the high bit. Byte comparisons
// have separate mask and vector paths.
constexpr bool same_integer_layout(Word a, Word b) {
    const auto tag = a & mask;
    if (tag != (b & mask))
        return false;
    return tag == number_tag || tag == fixed_tag || (tag == index_tag && !((a ^ b) & wide_bit));
}
constexpr Word form_word(Kind kind) {
    return form_tag + (Word(kind) << 3);
}
constexpr bool primitive_form(Word x) {
    return (x & mask) == (form_tag & mask) && x >= form_tag;
}
} // namespace hap::rt::transient

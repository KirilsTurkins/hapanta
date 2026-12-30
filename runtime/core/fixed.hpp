#pragma once
#include "core/value.hpp"

#include <type_traits>
#include <utility>

namespace hap::rt {
// Dispatch once per array. All widths, including unsigned 64-bit, keep
// their native range. Bool and byte share storage but retain distinct kinds.
template <class F> decltype(auto) with_fixed(Kind k, F&& f) {
    switch (k) {
    case Kind::i8:
        return f.template operator()<int8_t>();
    case Kind::i16:
        return f.template operator()<int16_t>();
    case Kind::i32:
        return f.template operator()<int32_t>();
    case Kind::i64:
        return f.template operator()<int64_t>();
    case Kind::u8:
        return f.template operator()<uint8_t>();
    case Kind::u16:
        return f.template operator()<uint16_t>();
    case Kind::u32:
        return f.template operator()<uint32_t>();
    case Kind::u64:
        return f.template operator()<uint64_t>();
    default:
        throw std::invalid_argument("expected fixed integer data");
    }
}
template <class T> Integer widen(T v) {
    static_assert(std::is_integral_v<T>);
    if constexpr (std::is_signed_v<T>)
        return Integer(v);
    else
        return Integer::natural(v);
}

Integer fixed_integer(const V& x, size_t i = 0);
V fixed_scalar(Kind kind, const Integer& n);
V fixed_literal(Kind kind, uint64_t bits);
V widen_fixed(const V& x);
} // namespace hap::rt

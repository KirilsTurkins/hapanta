#pragma once
#include "core/fixed.hpp"

namespace hap::rt {
inline bool index_kind(Kind k) {
    return k == Kind::integer || fixed(k);
}

// Bracket indices accept the full set of integer storage kinds. Keep
// unrelated count and dimension arguments on their existing ℤ contract.
inline int64_t ordinal(const V& key) {
    if (!fixed(key.kind))
        return index(key);
    if (!key.scalar() || key.form)
        throw std::invalid_argument("expected one integer index");
    return fixed_integer(key).signed64();
}
template <class T> int64_t ordinal_number(T value) {
    if constexpr (std::is_same_v<T, uint64_t>)
        if (value > INT64_MAX)
            return Integer::natural(value).signed64();
    return static_cast<int64_t>(value);
}
inline size_t normalize_index(int64_t i, size_t n, bool endpoint = false) {
    if (n > INT64_MAX)
        throw std::invalid_argument("cannot index an unknown or oversized axis");
    if (i < 0)
        i += static_cast<int64_t>(n);
    if (i < 0 || uint64_t(i) > n || (!endpoint && uint64_t(i) == n))
        throw std::out_of_range("index " + std::to_string(i) + " outside axis of length " +
                                std::to_string(n));
    return static_cast<size_t>(i);
}
} // namespace hap::rt

#pragma once

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <type_traits>
#include <vector>

namespace hap::rt::radix {
using Order = std::vector<size_t>;

// Grade places NaNs after all numbers in both directions. The original
// values never move through these conversions, only their sort keys.
template <class T> auto key(T x, bool descending) {
    using U = std::conditional_t<sizeof(T) <= 4, uint32_t, uint64_t>;
    constexpr U sign = U{1} << (8 * sizeof(U) - 1);
    U bits;
    if constexpr (std::is_floating_point_v<T>) {
        if (std::isnan(x))
            return ~U{};
        bits = std::bit_cast<U>(x);
        if (bits == sign)
            bits = 0;
        bits = bits & sign ? ~bits : bits ^ sign;
    } else {
        bits = static_cast<U>(x);
        if constexpr (std::is_signed_v<T>)
            bits ^= sign;
    }
    return descending ? ~bits : bits;
}
// A monotone input only needs a walk over the selected run ends. When
// reversing direction, a partial run at the cutoff must keep its first
// indices for take and its last indices for take from the back.
template <class Read> bool monotone(size_t n, size_t count, bool tail, Read read, Order& out) {
    size_t i = 1;
    while (i < n && read(i - 1) == read(i))
        ++i;
    const bool reverse = i < n && read(i - 1) > read(i);
    if (reverse) {
        while (i < n && read(i - 1) >= read(i))
            ++i;
    } else {
        while (i < n && read(i - 1) <= read(i))
            ++i;
    }
    if (i < n)
        return false;
    out.resize(count);
    if (!reverse) {
        std::iota(out.begin(), out.end(), tail ? n - count : 0);
    } else if (tail) {
        for (size_t first = 0; count;) {
            auto end = first + 1;
            while (end < n && read(end) == read(first))
                ++end;
            const auto take = std::min(count, end - first);
            count -= take;
            for (size_t j = 0; j < take; ++j)
                out[count + j] = end - take + j;
            first = end;
        }
    } else {
        for (size_t end = n, filled = 0; filled < count;) {
            auto first = end - 1;
            while (first && read(first - 1) == read(end - 1))
                --first;
            const auto take = std::min(count - filled, end - first);
            for (size_t j = 0; j < take; ++j)
                out[filled++] = first + j;
            end = first;
        }
    }
    return true;
}
Order order(const std::vector<uint32_t>& keys);
Order order(const std::vector<uint64_t>& keys);
} // namespace hap::rt::radix

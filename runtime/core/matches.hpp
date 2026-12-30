#pragma once

#include "array/array.hpp"
#include "core/filter.hpp"

#include <algorithm>
#include <bit>

namespace hap::rt::selection {
// Shared by a kernel that produces one 64-cell mask on demand and a
// packed flag vector reused by independent consumers.
template <class Matches> V indices(const Matches& input, P amount) {
    const auto n = input.size();
    const auto [limit, tail] = take_limit(amount, n);
    Numbers out;
    for (size_t i = 0; i < n && out.size() < limit; i += 64) {
        const auto count = std::min<size_t>(64, n - i);
        const auto base = tail ? n - i - count : i;
        auto bits = input.mask(base, count);
        while (bits && out.size() < limit) {
            const auto bit = tail ? 63 - std::countl_zero(bits) : std::countr_zero(bits);
            out.emplace_back(Integer::natural(base + bit));
            bits ^= size_t{1} << bit;
        }
    }
    if (tail)
        std::reverse(out.begin(), out.end());
    auto shape = vector_shape(out.size());
    return stored(Kind::integer, std::move(out), std::move(shape));
}
template <class Item, bool sum, class Matches> V gather(const Matches& input, const V& data, Site site) {
    const auto& src = data.get<std::vector<Item>>();
    std::vector<Item> out;
    Ordered<Item> total;
    const auto n = input.size();
    for (size_t i = 0; i < n; i += 64) {
        const auto count = std::min<size_t>(64, n - i);
        auto bits = input.mask(i, count);
        if constexpr (!sum) {
            if (!i && std::popcount(bits) >= 32)
                out.reserve(n);
            if (bits == SIZE_MAX) {
                out.insert(out.end(), src.data() + i, src.data() + i + 64);
                continue;
            }
        }
        for (; bits; bits &= bits - 1) {
            const auto item = src[i + std::countr_zero(bits)];
            if constexpr (sum)
                total.append(item, site);
            else
                out.push_back(item);
        }
    }
    if constexpr (sum)
        return stored(data.kind, std::vector<Item>{total.total});
    else {
        Shape shape{{data.shape[0].name, out.size(), {}}};
        return stored(data.kind, std::move(out), std::move(shape));
    }
}
} // namespace hap::rt::selection

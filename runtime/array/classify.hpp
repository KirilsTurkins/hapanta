#pragma once

#include "array/keys.hpp"

#include <algorithm>
#include <optional>

namespace hap::rt {
// The index is meaningful only in encounter order. Call the consumer as
// each original position is classified. False stops at a checked failure.
template <class Read, class Emit> std::optional<bool> dense_keys(size_t n, Read read, Emit emit) {
    if (!n)
        return true;
    const auto budget = std::min<size_t>(1u << 16, 2 * n + 8);
    int64_t lo = INT32_MAX, hi = INT32_MIN;
    for (size_t i = 0; i < n; ++i) {
        int64_t v;
        if (!read(i, v))
            return {};
        lo = std::min(lo, v);
        hi = std::max(hi, v);
        if (static_cast<size_t>(hi - lo) >= budget)
            return {};
    }
    std::vector<uint32_t> ids(static_cast<size_t>(hi - lo) + 1, UINT32_MAX);
    uint32_t count = 0;
    for (size_t i = 0; i < n; ++i) {
        int64_t v = 0;
        read(i, v);
        auto& group = ids[static_cast<size_t>(v - lo)];
        if (group == UINT32_MAX)
            group = count++;
        if (!emit(i, group))
            return false;
    }
    return true;
}

template <class Emit> bool classify(const V& keys, Emit emit) {
    const auto n = keys.size();
    if (keys.kind == Kind::flag) {
        const auto& flags = keys.get<Flags>();
        size_t ids[2]{unknown, unknown};
        size_t count = 0;
        for (size_t i = 0; i < n; ++i) {
            auto& g = ids[flags[i] != 0];
            if (g == unknown)
                g = count++;
            if (!emit(i, g))
                return false;
        }
        return true;
    }
    if (keys.kind == Kind::i32) {
        const auto& data = keys.get<Ints>();
        auto result = dense_keys(
            n,
            [&](size_t i, int64_t& v) {
                v = data[i];
                return true;
            },
            emit);
        if (result)
            return *result;
    } else if (keys.kind == Kind::integer) {
        const auto& data = keys.get<Numbers>();
        auto result = dense_keys(n, [&](size_t i, int64_t& v) { return data[i].n.small_operand(v); }, emit);
        if (result)
            return *result;
    }
    Table ids;
    ids.reserve(std::min<size_t>(n, 4096));
    for (size_t i = 0; i < n; ++i) {
        auto it = ids.try_emplace(Key{&keys, i}, ids.size()).first;
        if (!emit(i, it->second))
            return false;
    }
    return true;
}
} // namespace hap::rt

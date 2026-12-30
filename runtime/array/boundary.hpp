#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace hap::rt {
// Per-operation memoization for repeated probes in small alphabets.
// The key vector is immutable for the duration of a call. Verify the full
// key on every cache hit, even for narrow or negative signed values.
template <class T> class BoundarySearch {
    std::span<const T> keys;
    struct Entry {
        T key;
        size_t position;
    };
    std::array<Entry, 64> cache;
    uint64_t valid = 0;
    bool memo, descending;

    size_t search(T x) const {
        size_t lo = 0, hi = keys.size();
        while (lo < hi) {
            const size_t mid = lo + (hi - lo) / 2;
            if (descending ? keys[mid] > x : keys[mid] < x)
                lo = mid + 1;
            else
                hi = mid;
        }
        return lo;
    }

  public:
    BoundarySearch(std::span<const T> data, size_t n, bool down = false)
        : keys(data), memo(n >= 32 && data.size() > 8), descending(down) {}
    size_t operator()(T x) {
        if (!memo)
            return search(x);
        const auto i = (uint64_t(x) * 0x9e3779b97f4a7c15ull) >> 58;
        const auto bit = uint64_t{1} << i;
        auto& entry = cache[i];
        if ((valid & bit) && entry.key == x)
            return entry.position;
        const auto position = search(x);
        entry = {x, position};
        valid |= bit;
        return position;
    }
};
} // namespace hap::rt

#include "array/radix.hpp"
#include "core/work.hpp"

#include <algorithm>
#include <array>
#include <numeric>

namespace hap::rt::radix {
namespace {
struct alignas(64) Buckets {
    std::array<size_t, 256> offsets{};
};

// Pack a limb of the normalized key above its source position. The
// scatter can carry it forward for four byte passes. Only the transition
// to the upper limb of a 64-bit key needs an indirect read.
template <class U> size_t pack(U key, unsigned limb, size_t index) {
    return (size_t(uint32_t(size_t(key) >> limb)) << 32) | index;
}

template <class U> void serial_counts(const std::vector<U>& keys, Buckets* bins) {
    // All byte frequencies are invariant under permutation.
    for (const auto key : keys) {
        ++bins[0].offsets[key & 255];
        ++bins[1].offsets[(key >> 8) & 255];
        ++bins[2].offsets[(key >> 16) & 255];
        ++bins[3].offsets[(key >> 24) & 255];
        if constexpr (sizeof(U) == 8) {
            ++bins[4].offsets[(key >> 32) & 255];
            ++bins[5].offsets[(key >> 40) & 255];
            ++bins[6].offsets[(key >> 48) & 255];
            ++bins[7].offsets[key >> 56];
        }
    }
}

// Divide each bucket into consecutive source blocks. The scatter can
// complete in any order because a later block only writes after every
// earlier one, even for an input consisting mostly of equal values.
template <class U> Order scatter(const std::vector<U>& keys, U varying) {
    const auto n = keys.size();
    constexpr size_t grain = 131072;
    const size_t parts = n < 2 * grain ? 1 : std::min<size_t>(n / grain, work::capacity());
    const size_t width = (n + parts - 1) / parts;
    std::vector<Buckets> bins(parts == 1 ? sizeof(U) : parts);
    if (parts == 1)
        serial_counts(keys, bins.data());
    Order current(n), next(n);
    const bool packed = n <= UINT32_MAX;
    unsigned previous = 0;
    bool initial = true;
    for (unsigned shift = 0; varying; varying >>= 8, shift += 8) {
        if (!(varying & 255))
            continue;
        const bool last = varying < 256;
        const unsigned limb = shift & 32;
        const auto digit = [=](size_t item) { return (item >> (32 + (shift & 31))) & 255u; };
        auto* counts = bins.data() + (parts == 1 ? shift / 8 : 0);
        const auto* src = current.data();
        auto* dst = next.data();
        const auto* values = keys.data();
        if (parts > 1)
            work::split(parts, 1, 1, [&](size_t base, size_t count) noexcept -> uint64_t {
                for (size_t block = base; block < base + count; ++block) {
                    auto& offsets = counts[block].offsets;
                    offsets.fill(0);
                    const auto end = std::min(n, (block + 1) * width);
                    for (auto i = block * width; i < end; ++i) {
                        if (initial)
                            ++offsets[(values[i] >> shift) & 255];
                        else if (!packed)
                            ++offsets[(values[src[i]] >> shift) & 255];
                        else if (limb != previous)
                            ++offsets[(values[uint32_t(src[i])] >> shift) & 255];
                        else
                            ++offsets[digit(src[i])];
                    }
                }
                return 0;
            });
        size_t first = 0;
        for (size_t bucket = 0; bucket < 256; ++bucket)
            for (size_t b = 0; b < parts; ++b) {
                auto& cell = counts[b].offsets[bucket];
                const auto count = cell;
                cell = first;
                first += count;
            }
        work::split(parts, 1, 1, [&](size_t base, size_t count) noexcept -> uint64_t {
            for (size_t block = base; block < base + count; ++block) {
                auto& offsets = counts[block].offsets;
                const auto begin = block * width;
                const auto end = std::min(n, (block + 1) * width);
                if (initial) {
                    for (auto i = begin; i < end; ++i) {
                        auto key = values[i];
                        dst[offsets[(key >> shift) & 255]++] = packed && !last ? pack(key, limb, i) : i;
                    }
                } else if (!packed) {
                    for (auto i = begin; i < end; ++i)
                        dst[offsets[(values[src[i]] >> shift) & 255]++] = src[i];
                } else if (limb != previous) {
                    for (auto i = begin; i < end; ++i) {
                        auto index = uint32_t(src[i]);
                        auto key = values[index];
                        dst[offsets[(key >> shift) & 255]++] = last ? index : pack(key, limb, index);
                    }
                } else {
                    const auto mask = last ? size_t{UINT32_MAX} : SIZE_MAX;
                    for (auto i = begin; i < end; ++i)
                        dst[offsets[digit(src[i])]++] = src[i] & mask;
                }
            }
            return 0;
        });
        initial = false;
        previous = limb;
        current.swap(next);
    }
    return current;
}

template <class U> Order sort(const std::vector<U>& keys) {
    const auto n = keys.size();
    Order ordered;
    if (monotone(n, n, false, [&](size_t i) { return keys[i]; }, ordered))
        return ordered;
    if (n < 128) {
        Order result(n);
        std::iota(result.begin(), result.end(), size_t{});
        std::stable_sort(result.begin(), result.end(), [&](size_t a, size_t b) { return keys[a] < keys[b]; });
        return result;
    }
    U lo = keys[0], hi = lo, varying = 0;
    for (const auto x : keys) {
        lo = std::min(lo, x);
        hi = std::max(hi, x);
        varying |= x ^ keys[0];
    }
    if (hi - lo < std::min<size_t>(n / 2, 65536)) {
        // Direct counting also handles a short interval across zero,
        // where the sign change would otherwise require every pass.
        std::vector<size_t> starts(hi - lo + 1);
        for (const auto x : keys)
            ++starts[x - lo];
        size_t cursor = 0;
        for (auto& entry : starts) {
            const auto count = entry;
            entry = cursor;
            cursor += count;
        }
        Order result(n);
        for (size_t i = 0; i < n; ++i)
            result[starts[keys[i] - lo]++] = i;
        return result;
    }
    return scatter(keys, varying);
}
} // namespace
Order order(const std::vector<uint32_t>& keys) {
    return sort(keys);
}
Order order(const std::vector<uint64_t>& keys) {
    return sort(keys);
}
} // namespace hap::rt::radix

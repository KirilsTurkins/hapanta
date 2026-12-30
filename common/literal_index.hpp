#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace hap::rt {
// This header is followed by mask+1 little-endian uint16_t entries.
// Each nonzero entry is a one-based ordinal into the live equation
// list. A complete family of constant results can append one value
// word per equation in source order. The binding always stays live.
struct LiteralIndex {
    uint64_t scale;
    uint16_t count, mask;
    uint8_t shift, probes, flags, offset;
    static constexpr uint8_t text = 1, results = 2;

    size_t bytes() const {
        return sizeof(*this) + (size_t(mask) + 1) * sizeof(uint16_t);
    }
    uint64_t answer(size_t ordinal) const {
        uint64_t value;
        std::memcpy(&value, reinterpret_cast<const uint8_t*>(this) + bytes() + ordinal * sizeof(value),
                    sizeof(value));
        return value;
    }

    uint64_t token(std::string_view s) const {
        const auto n = s.size();
        if (n < 4) {
            uint64_t value = n;
            for (unsigned char c : s)
                value = value * 256 + c;
            return value;
        }
        // Sample a four-byte window and the suffix. Even an unbounded
        // request needs at most two loads before checking a candidate.
        uint32_t first, last;
        std::memcpy(&first, s.data() + std::min<size_t>(offset, n - 4), 4);
        std::memcpy(&last, s.data() + n - 4, 4);
        return (uint64_t(first) << 32 | last) ^ uint64_t(n);
    }
    uint32_t bucket(uint64_t key) const {
        return static_cast<uint32_t>((key * scale) >> shift);
    }
};
static_assert(sizeof(LiteralIndex) == 16);
} // namespace hap::rt

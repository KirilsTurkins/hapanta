#pragma once

#include <algorithm>
#include <cstdint>

namespace hap::rt::transient {
// Publishing an immutable tree charges per occurrence, even if several
// fields refer to the same value. Depth is relative to the root, so a
// previously checked value can also be tested in a deeper context.
struct RecoveryCost {
    static constexpr unsigned limit = 128, levels = 16;
    static constexpr uint16_t marker = 0x8000;
    // Kept only on checked scratch nodes. A successful whole-argument
    // test for a concrete request input sets this bit independently.
    static constexpr uint16_t concrete = 0x4000;
    unsigned visits = 0, depth = 0;

    static constexpr RecoveryCost leaf() {
        return {1, 0};
    }

    constexpr bool include(RecoveryCost child) {
        if (!child.visits || child.visits > limit - visits || child.depth >= levels)
            return false;
        visits += child.visits;
        depth = std::max(depth, 1 + child.depth);
        return true;
    }
    constexpr bool fits(unsigned remaining, unsigned level) const {
        return visits && visits <= remaining && level <= levels && depth <= levels - level;
    }

    // Only composite scratch nodes may carry this value. Bit 15
    // separates it from a one-based link into the same scratch area.
    constexpr uint16_t packed() const {
        return visits ? static_cast<uint16_t>(marker | (depth << 8) | visits) : 0;
    }
    static constexpr RecoveryCost read(uint16_t code) {
        if (!(code & marker))
            return {};
        return {code & 255u, (code >> 8) & 63u};
    }
};
static_assert(RecoveryCost::limit <= 255 && RecoveryCost::levels <= 63);
} // namespace hap::rt::transient

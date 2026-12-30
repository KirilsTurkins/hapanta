#pragma once

#include <cstdint>
#include <cstring>

namespace hap {
// Static descriptor for one committed request. After the header come
// the live slot bytes, then one unaligned uint32_t per lexical capture.
// The reply id selects a landing point in the shared recovery body.
struct CheckpointMask {
    static constexpr unsigned flags = 0, count = 1, entry = 2, header = 3;
    static constexpr unsigned left = 1, right = 2, limit = 31;
    static constexpr char encode(unsigned parameters, unsigned captures) {
        return static_cast<char>(parameters | (captures << 2));
    }
    static uint32_t ordinal(const uint8_t* plan, unsigned index) {
        uint32_t value;
        std::memcpy(&value, plan + header + plan[count] + index * sizeof(value), sizeof(value));
        return value;
    }
    static constexpr unsigned captures(uint8_t mask) {
        return mask >> 2;
    }
};
static_assert(CheckpointMask::captures(CheckpointMask::encode(3, CheckpointMask::limit)) ==
              CheckpointMask::limit);
} // namespace hap

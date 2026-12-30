#pragma once

#include <cstdint>

namespace hap {
// A private membership vector can instead supply its only observer.
// A nonzero vocabulary size denotes length-coded COFF keys. Zero
// denotes the ordinary second argument, including an empty vector.
enum class MemberUse : uint8_t { flags, all, any, odd, count, positions, indices };
struct MemberQuery {
    MemberUse use;
    uint32_t vocabulary = 0;
    constexpr uint64_t encode() const {
        return (uint64_t(vocabulary) << 8) | uint64_t(use);
    }
    static constexpr MemberQuery read(uint64_t bits) {
        return {MemberUse(bits & 255), static_cast<uint32_t>(bits >> 8)};
    }
};
} // namespace hap

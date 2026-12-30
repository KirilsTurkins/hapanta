#pragma once

#include <cstdint>

namespace hap {
enum class BytePredicate : uint8_t { equal, ne, lt, le, gt, ge };
enum class ByteUse : uint8_t { positions, count, all, any, odd, flags, first_true, first_false };
struct ByteQuery {
    BytePredicate test;
    ByteUse use;
    bool threshold_left;
    bool tree;
    uint64_t encode() const {
        return uint64_t(test) | (uint64_t(use) << 8) | (uint64_t(threshold_left) << 16) |
               (uint64_t(tree) << 17);
    }
    static ByteQuery read(uint64_t bits) {
        return {BytePredicate(bits & 255), ByteUse((bits >> 8) & 255), bool(bits & 0x10000),
                bool(bits & 0x20000)};
    }
    bool valid() const {
        return test <= BytePredicate::ge && use <= ByteUse::first_false &&
               (!tree || (use >= ByteUse::all && use <= ByteUse::odd));
    }
};

// Two bytes describe a literal comparison against a stream of markers.
// The operand order is retained for failures on non-byte data.
struct ByteThreshold {
    uint8_t level;
    BytePredicate test;
    bool left;
    static ByteThreshold read(const char* packed) {
        const auto flags = static_cast<uint8_t>(packed[1]);
        return {static_cast<uint8_t>(packed[0]), BytePredicate(flags >> 1), bool(flags & 1)};
    }
    char mode() const {
        return static_cast<char>((unsigned(test) << 1) | unsigned(left));
    }
};
} // namespace hap

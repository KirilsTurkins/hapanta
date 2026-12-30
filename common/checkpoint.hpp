#pragma once

#include <cstdint>

namespace hap::debug {
// One-based UTF-16 coordinates on the private compiler/runtime boundary.
// A checkpoint covers [start, end), even for a continued expression.
struct Location {
    uint32_t line{}, column{};

    constexpr uint64_t pack() const {
        return (uint64_t{line} << 32) | column;
    }
    static constexpr Location from(uint64_t packed) {
        return {uint32_t(packed >> 32), uint32_t(packed)};
    }
};
} // namespace hap::debug

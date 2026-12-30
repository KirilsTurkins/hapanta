#pragma once

#include <cstdint>

namespace hap::device::turing {
// One independent load scoreboard per input. The verified schedule uses only R0..R13.
inline constexpr uint32_t max_sources = 4, register_limit = 14;

// Pointers to input zero, output and any remaining inputs, followed by
// the lane count and (for more than one input) a stride for each source.
struct Layout {
    uint32_t inputs;
    constexpr uint32_t minimum_registers() const {
        return inputs <= 2 ? 10 : 6 + 2 * inputs;
    }
    constexpr bool accepts(uint32_t registers) const {
        return inputs && inputs <= max_sources && registers >= minimum_registers() &&
               registers <= register_limit;
    }
    constexpr uint32_t pointers() const {
        return inputs + 1;
    }
    constexpr uint32_t arguments() const {
        return pointers() + 1 + (inputs == 1 ? 0 : inputs);
    }
    constexpr uint32_t offset(uint32_t slot) const {
        return slot < pointers() ? 8 * slot : 8 * pointers() + 4 * (slot - pointers());
    }
    constexpr uint32_t bytes(uint32_t slot) const {
        return slot < pointers() ? 8 : 4;
    }
};
} // namespace hap::device::turing

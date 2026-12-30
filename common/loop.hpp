#pragma once
#include <cstdint>

namespace hap::loop {
enum class Element : uint8_t { integer, i32, i64, u8, flag, f64 };
struct Port {
    const void* data;
    int64_t value; // scalar value or length in elements
};
inline constexpr unsigned port_limit = 32, result_limit = 32;
struct Frame {
    Port ports[port_limit];
    int64_t height[port_limit];
    // UINT32_MAX means the full signed domain. A smaller value
    // certifies 0 <= cell <= upper for every cell of this port.
    uint32_t upper[port_limit];
    // Set only on immutable inputs whose successive i32 values
    // are exactly one apart. Every subspan preserves the same step.
    uint32_t ascending = 0;
    void set_ascending(unsigned slot, bool unit_step) {
        const auto mask = uint32_t{1} << slot;
        ascending = unit_step ? ascending | mask : ascending & ~mask;
    }
};
inline constexpr uint64_t fuel = uint64_t{1} << 26;
} // namespace hap::loop

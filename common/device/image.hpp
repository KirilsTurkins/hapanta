#pragma once

#include <cstddef>
#include <cstdint>

namespace hap::device {
// Local, read-only host/device ABI. Only AOT finalization constructs
// these records. The native module immediately follows the header.
enum class Target : uint32_t { unused = 0, cpu = 1, sm75 = 75, xe_lp = 0x10009a60 };
enum class Lane : uint32_t { byte, word, real, rgba, i32, integer };
inline constexpr size_t lane_count = static_cast<size_t>(Lane::integer) + 1;
inline constexpr uint32_t block = 128, intel_width = 8;
inline constexpr size_t staging_bytes = 1u << 20;
static_assert(staging_bytes % (intel_width * 4) == 0);
inline const char* description(Target target) {
    switch (target) {
    case Target::sm75:
        return "NVIDIA sm_75";
    case Target::xe_lp:
        return "Intel Xe-LP";
    default:
        return "CPU";
    }
}
// Probe is a developer diagnostic. It still enforces every device,
// layout, range and result guard. Only the cost decision is skipped.
enum class Mode : uint32_t { automatic, trace, probe };
struct Work {
    uint8_t steps, cpu, gpu, lanes;
};
inline constexpr uint32_t format = 0x04475048;
struct Image {
    uint32_t magic;
    Target target;
    Lane lane;
    uint32_t bytes;
    Mode mode;
    uint32_t arity;
    uint32_t limit; // Maximum proved input magnitude for signed arithmetic.
    uint32_t next;  // Distance to another specialization, or zero.
    Work work;
    int32_t cpu_offset; // Optional relative address of the fused host loop.
    bool trace() const noexcept {
        return mode != Mode::automatic;
    }
};
static_assert(sizeof(Image) == 40 && offsetof(Image, cpu_offset) == 36);
} // namespace hap::device

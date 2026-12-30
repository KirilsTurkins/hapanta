#pragma once

#include "common/device/image.hpp"
#include "common/device/inputs.hpp"

#include <cstddef>
#include <chrono>
#include <span>

namespace hap::device {
// All arguments are host buffers. Output is unpublished until the
// complete transfer succeeds. Adapters only see compiler-owned modules.
enum class Status { complete, unavailable, rejected, lost };
// A shared view of the adapter caches for placement. Only contains
// references to immutable images in the current native generation.
inline constexpr size_t module_slots = 16;
void resident(const Image&, size_t index) noexcept;
void unavailable(Target) noexcept;
struct Input {
    const void* data{};
    bool broadcast{};
};
using Inputs = std::span<const Input>;
// Wall time for one real submission. Queue wait, context/module setup
// and actual commands are distinct. A failed operation is never sampled.
struct Dispatch {
    using Clock = std::chrono::steady_clock;
    Clock::time_point entered{}, queued{}, acquired{}, submitted{};
    double wait{}, setup{}, commands{};
    void finish() noexcept {
        const auto end = Clock::now();
        using Ns = std::chrono::duration<double, std::nano>;
        wait = Ns(acquired - queued).count();
        setup = Ns(queued - entered + (submitted - acquired)).count();
        commands = Ns(end - submitted).count();
    }
};
Status submit_nvidia(const Image&, Inputs, void* output, size_t count, Dispatch&);
Status submit_intel(const Image&, Inputs, void* output, size_t count, Dispatch&);
Status execute(const Image&, Inputs, void* output, size_t count, Dispatch&) noexcept;
} // namespace hap::device

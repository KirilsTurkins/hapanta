#pragma once

#include "device/cost.hpp"
#include "device/execute.hpp"
#include "device/queue.hpp"

#include <chrono>

namespace hap::device {
// One observation for one ordinary call. No duplicated application work.
// Only a successful CPU or GPU result commits a timing to the history.
class Trial {
    using Clock = std::chrono::steady_clock;
    const Image* image{};
    Batch batch{};
    State state{};
    Estimate price{};
    Clock::time_point start{};
    bool device{};

  public:
    Dispatch dispatch;
    bool choose(const Image&, Batch, Reservation&) noexcept;
    void finish() noexcept;
    bool measuring_cpu() const noexcept {
        return image && !device && batch.host != HostLoop::fused;
    }
};
} // namespace hap::device

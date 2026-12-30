#pragma once

#include "cost.hpp"

#include <atomic>

namespace hap::device {
// Each adapter serializes commands on one session. Count the estimated
// time already promised to competing calls. This only influences placement,
// never access to an adapter or its output. The session mutex remains the
// authority on driver access.
class Backlog {
    std::atomic<uint64_t> pending{};
    friend class Reservation;
};

// Lives on the stack of device_map. A failed bound, an exception or an
// adapter error releases the claim before the ordinary CPU rule runs.
class Reservation {
    Backlog* owner{};
    uint64_t ns{};

  public:
    Reservation() = default;
    Reservation(const Reservation&) = delete;
    Reservation& operator=(const Reservation&) = delete;
    ~Reservation() {
        if (owner)
            owner->pending.fetch_sub(ns, std::memory_order_relaxed);
    }

    bool claim(Backlog& line, Estimate& price) noexcept {
        if (owner || !price.submit())
            return false;
        // Count only time occupying the session. Setup credit can make
        // a series profitable, but the next caller still has to wait for
        // the actual initialization. Never include a previous queue wait.
        constexpr double max_ns = 1e12;
        ns = static_cast<uint64_t>(std::clamp(price.setup + price.service, 1.0, max_ns));
        auto ahead = line.pending.load(std::memory_order_relaxed);
        for (;;) {
            price.queued = static_cast<double>(ahead);
            if (!price.profitable() || ahead > UINT64_MAX - ns) {
                price.reason = Decision::queue;
                return false;
            }
            if (line.pending.compare_exchange_weak(ahead, ahead + ns, std::memory_order_relaxed)) {
                owner = &line;
                return true;
            }
        }
    }
};
} // namespace hap::device

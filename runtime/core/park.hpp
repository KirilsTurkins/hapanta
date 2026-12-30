#pragma once

#include "core/poll.hpp"

#include <chrono>
#include <condition_variable>
#include <list>
#include <mutex>
#include <stop_token>

namespace hap::rt {
// A simulated deadline can advance as soon as its last runnable
// worker blocks or completes and at least one operation is waiting.
// The clock owner updates the time after all children have joined.
class LogicalWorkers {
    std::mutex guard;
    size_t runnable = 1, sleeping = 0;
    bool elapsed = false;

    void leave(bool waiting) noexcept {
        {
            std::lock_guard lock(guard);
            if (waiting)
                ++sleeping;
            if (--runnable || !sleeping || elapsed)
                return;
            elapsed = true;
        }
        stop.request_stop();
    }

  public:
    std::stop_source stop;
    bool expired() {
        std::lock_guard lock(guard);
        return elapsed;
    }
    void add() noexcept {
        std::lock_guard lock(guard);
        ++runnable;
    }
    void finish() noexcept {
        leave(false);
    }
    void suspend() noexcept {
        leave(true);
    }
    void resume() noexcept {
        std::lock_guard lock(guard);
        --sleeping;
        ++runnable;
    }
};

// Native primitives borrow the calling task's cancellation and deadline
// without linking a scheduler into programs that do not use one.
struct WaitLimits {
    std::stop_token stop;
    std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::time_point::max();
    LogicalWorkers* workers = nullptr;
};
inline thread_local WaitLimits (*wait_limits)() = nullptr;

// Both wait and notify require the mutex protecting the predicate.
// Account for a newly runnable worker before its producer can finish.
// Waiting until the woken thread reacquires the lock would introduce a
// race between virtual time expiry and a successful notification.
class TaskEvent {
    std::condition_variable_any signal;
    std::list<LogicalWorkers*> waiting;

  public:
    void notify_all() noexcept {
        for (auto& workers : waiting)
            if (workers) {
                workers->resume();
                workers = nullptr;
            }
        signal.notify_all();
    }
    template <class Ready> void wait(std::unique_lock<std::mutex>& lock, Ready ready) {
        if (poll_tasks)
            poll_tasks();
        if (ready())
            return;
        if (!wait_limits)
            signal.wait(lock, ready);
        else {
            const auto limits = wait_limits();
            const auto it = limits.workers ? waiting.insert(waiting.end(), limits.workers) : waiting.end();
            if (limits.workers)
                limits.workers->suspend();
            auto leave = [&] {
                if (it == waiting.end())
                    return;
                if (*it)
                    (*it)->resume();
                waiting.erase(it);
            };
            try {
                if (limits.deadline == std::chrono::steady_clock::time_point::max())
                    signal.wait(lock, limits.stop, ready);
                else
                    signal.wait_until(lock, limits.stop, limits.deadline, ready);
            } catch (...) {
                leave();
                throw;
            }
            leave();
        }
        if (poll_tasks)
            poll_tasks();
    }
};
} // namespace hap::rt

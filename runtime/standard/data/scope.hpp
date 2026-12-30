#pragma once
#include "standard/data/library.hpp"
#include "core/park.hpp"

#include <atomic>
#include <chrono>
#include <mutex>
#include <stop_token>

namespace hap::rt::lib {
// All aliases of a borrowed port share the same lifetime. Even a request
// built while the port was live must recheck it when performed.
struct Lease {
    std::atomic<bool> live = true;
    void check() const {
        require(live.load(), "borrowed capability used outside its scope");
    }
};
struct Borrow {
    std::shared_ptr<Lease> life = std::make_shared<Lease>();
    Borrow() = default;
    Borrow(const Borrow&) = delete;
    ~Borrow() {
        life->live.store(false);
    }
    V verb(Operation op) const {
        return callable(
            [guard = life, fn = std::move(op)](P left, P right, Site site) {
                guard->check();
                return fn(left, right, site);
            },
            true);
    }
};
using Monotonic = std::chrono::steady_clock;
struct Cancelled : Fault {
    Cancelled() : Fault("request cancelled") {}
};
struct Context {
    std::stop_token stop, drain;
    std::function<void()> ready;
    Monotonic::time_point deadline = Monotonic::time_point::max();
    std::optional<Integer> logical_end;
    std::shared_ptr<LogicalWorkers> workers;
    size_t nested = 0;
    void poll() const {
        // A scope without a wall-clock limit can still be cancelled.
        if (stop.stop_requested() ||
            (deadline != Monotonic::time_point::max() && Monotonic::now() >= deadline))
            throw Cancelled{};
    }
};
inline thread_local Context context;
struct Enter {
    Context old = context;
    void (*prior)() = poll_tasks;
    WaitLimits (*prior_limits)() = wait_limits;
    explicit Enter(Context local) {
        context = std::move(local);
        poll_tasks = [] { context.poll(); };
        wait_limits = [] { return WaitLimits{context.stop, context.deadline, context.workers.get()}; };
    }
    Enter(const Enter&) = delete;
    ~Enter() {
        context = std::move(old);
        poll_tasks = prior;
        wait_limits = prior_limits;
    }
};
} // namespace hap::rt::lib

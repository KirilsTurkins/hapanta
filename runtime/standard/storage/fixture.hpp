#pragma once
#include "standard/data/scope.hpp"
#include "standard/data/sequence.hpp"

namespace hap::rt::lib {
struct Journal {
    std::mutex guard;
    Cells events;
    size_t limit = 4096;
    void add(std::string name, V detail = unit()) {
        std::lock_guard lock(guard);
        require(events.size() < limit, "test trace budget exceeded");
        auto seq = natural(events.size());
        events.push_back(
            record({{"sequence", seq}, {"event", text(std::move(name))}, {"detail", std::move(detail)}}));
    }
    // A detail may capture a borrowed operation that itself owns the
    // journal. Sever that edge on both success and unwinding. Release
    // captured resources only after unlocking, even on a failed run.
    Cells finish() {
        std::lock_guard lock(guard);
        limit = 0;
        return std::exchange(events, {});
    }
    V snapshot() {
        auto trace = finish();
        auto size = trace.size();
        auto type = record_form(
            {{"sequence", form(Kind::integer)}, {"event", form(Kind::text)}, {"detail", form(Kind::any)}});
        return stored(Kind::record, std::move(trace), vector_shape(size), std::move(type));
    }
};
struct Fixture : Borrow {
    std::shared_ptr<Journal> log = std::make_shared<Journal>();
    Enter local;
    explicit Fixture(const V& options) : local(context) {
        log->limit = count(option(options, "traceLimit", integer(4096)));
        auto ms = count(option(options, "timeoutMs", integer(30000)));
        require(ms <= 86400000, "test deadline exceeds one day");
        context.deadline = std::min(context.deadline, Monotonic::now() + std::chrono::milliseconds(ms));
        log->add("acquire");
        context.poll();
    }
    ~Fixture() {
        life->live.store(false);
        log->finish();
    }
    V observed(V reply) {
        life->live.store(false);
        log->add("release");
        context.poll();
        return tag("observed", record({{"reply", std::move(reply)}, {"trace", log->snapshot()}}));
    }
};
} // namespace hap::rt::lib

#include "standard/system/time.hpp"
#include "standard/data/providers.hpp"

#include <thread>

namespace hap::rt::lib {
namespace {
template <class F> Cells concurrent(size_t n, size_t limit, F work, std::stop_source* race = nullptr) {
    require(limit > 0, "expected a positive concurrency bound");
    if (!n)
        return {};
    auto cpu = std::max(2u, std::thread::hardware_concurrency());
    // Every contender may be parked waiting for the last one. Races
    // have a separate admission bound, including inside another group.
    const size_t budget = race ? 64 : context.nested ? 2 : std::min<size_t>(64, 2u * cpu);
    const auto width = std::min({n, limit, budget});
    Cells out(n);
    std::vector<std::exception_ptr> faults(n);
    std::stop_source cancel = race ? *race : std::stop_source{};
    std::stop_callback parent(context.stop, [&] { cancel.request_stop(); });
    Context child = context;
    child.stop = cancel.get_token();
    ++child.nested;
    std::atomic<size_t> cursor{0};
    auto execute = [&] {
        Enter enter(child);
        while (!child.stop.stop_requested()) {
            auto i = cursor.fetch_add(1);
            if (i >= n)
                break;
            Scope frame;
            try {
                context.poll();
                out[i] = work(i);
            } catch (const Cancelled&) {
                if (!child.stop.stop_requested())
                    faults[i] = std::current_exception();
                cancel.request_stop();
            } catch (...) {
                faults[i] = std::current_exception();
                cancel.request_stop();
            }
        }
    };
    {
        std::vector<std::jthread> workers;
        try {
            const auto group = context.workers;
            for (size_t i = 1; i < width; ++i) {
                if (group)
                    group->add();
                try {
                    workers.emplace_back([&, group] {
                        execute();
                        if (group)
                            group->finish();
                    });
                } catch (...) {
                    if (group)
                        group->finish();
                    throw;
                }
            }
            execute();
            if (group) {
                // The caller cannot make progress while joining. Do not
                // keep a virtual deadline alive solely for the join.
                group->finish();
                workers.clear();
                group->add();
            }
        } catch (...) {
            cancel.request_stop();
            throw;
        }
    }
    for (auto& f : faults)
        if (f)
            std::rethrow_exception(f);
    context.poll();
    return out;
}
void description(const V& job) {
    require(job.kind == Kind::request && job.scalar() && !job.form, "expected a request description");
}

} // namespace
HAP_STD(scope,Parallel) {
    positional(a);
    const auto limit = count(field(b, "limit"));
    if (!has(b, "run")) {
        require(!a.size() || a.kind == Kind::request, "expected a request description");
        if (has(b, "accept")) {
            auto accept = field(b, "accept");
            std::stop_source cancel;
            std::atomic<size_t> winner{a.size()};
            auto results = concurrent(a.size(), limit, [&](size_t i) {
                auto reply = perform(cell(a, i), site);
                auto none = a.size();
                if (truth(apply(accept, reply, site)) && winner.compare_exchange_strong(none, i))
                    cancel.request_stop();
                return reply;
            }, &cancel);
            auto i = winner.load();
            if (i == a.size())
                return tag("failed", replies(results));
            return record({{"index", natural(i)}, {"reply", std::move(results[i])}});
        }
        return replies(concurrent(a.size(), limit, [&](size_t i) { return perform(cell(a, i), site); }));
    }
    auto fn = field(b, "run");
    return replies(concurrent(a.size(), limit, [&](size_t i) {
        auto job = apply(fn, cell(a, i), site);
        description(job);
        return perform(job, site);
    }));
}
HAP_STD(scope,Deadline) {
    auto timer = clock_port(a, true);
    auto span = whole(field(b, "span"));
    auto work = field(b, "work");
    description(work);
    context.poll();
    Context inner = context;
    Integer logical;
    std::shared_ptr<LogicalWorkers> group;
    auto stop = [&] { group->stop.request_stop(); };
    std::optional<std::stop_callback<decltype(stop)>> parent;
    auto due = Monotonic::time_point::max();
    if (timer->logical) {
        logical = timer->sample() + span;
        if (!inner.logical_end || *inner.logical_end > logical)
            inner.logical_end = logical;
        group = std::make_shared<LogicalWorkers>();
        parent.emplace(inner.stop, stop);
        inner.stop = group->stop.get_token();
        inner.workers = group;
    } else {
        int64_t ns;
        auto start = Monotonic::now();
        if (!span.fits_signed(ns) || std::chrono::nanoseconds(ns) >= due - start)
            return outcome("unavailable");
        due = start + std::chrono::nanoseconds(ns);
        inner.deadline = std::min(inner.deadline, due);
    }
    try {
        Enter timed(inner);
        auto reply = perform(work, site);
        context.poll();
        if (timer->logical && timer->sample() >= logical)
            return outcome("expired");
        return tag("completed", reply);
    } catch (const Cancelled&) {
        context.poll();
        if (group && group->expired()) {
            std::lock_guard lock(timer->guard);
            if (timer->tick < *inner.logical_end)
                timer->tick = *inner.logical_end;
        }
        if ((timer->logical && timer->sample() >= logical) || Monotonic::now() >= due)
            return outcome("expired");
        throw;
    }
}

} // namespace hap::rt::lib

#include "standard/application/jobs.hpp"
#include "standard/data/providers.hpp"

#include <condition_variable>
#include <thread>

namespace hap::rt::lib::jobs {
namespace {
using namespace std::chrono;
struct Schedule {
    Task task;
    int64_t anchor, period;
    int64_t confirmed = -1;
    bool empty;
    V due;
    std::string name;
    explicit Schedule(const V& data)
        : task(field(data, "task")), anchor(index(field(data, "anchor"))),
          period(index(field(data, "period"))), empty(truth(field(data, "empty"))), due(field(data, "due")) {
        name = digest(pack(record({{"task", text(task.name)},
                                   {"version", integer(task.version)},
                                   {"anchor", integer(anchor)},
                                   {"period", integer(period)}})));
    }
    void tick(const V& queue, int64_t current, Site site) {
        // Only worker zero advances this cursor. After a successful commit
        // there can be no novel occurrence before the following period.
        if (current < anchor || (confirmed >= 0 && current - confirmed < period))
            return;
        db::Access access(queue);
        auto& e = access.db();
        db::Transaction tx(e);
        auto prior = e.query("SELECT nominal FROM hap_schedule WHERE name=?", {text(name)}, 1);
        auto previous = prior.empty() ? int64_t{-1} : index(prior[0][0]);
        auto window = record({{"now", integer(current)}, {"previous", integer(previous)}});
        auto result = apply(due, window, site);
        const auto latest = index(field(result, "latest"));
        if (latest > previous) {
            const auto times = field(result, "times");
            require(times.size() <= 1000 && latest <= current, "invalid schedule window");
            for (size_t i = 0; i < times.size(); ++i) {
                auto nominal = instant(whole(cell(times, i)));
                if (!has(submit(e, task, nominal, empty ? unit() : nominal, true), "enqueued"))
                    throw db::Error("scheduleConflict");
            }
            e.execute("INSERT INTO hap_schedule(name,nominal) VALUES(?,?) ON CONFLICT(name) "
                      "DO UPDATE SET nominal=excluded.nominal",
                      {text(name), integer(latest)});
        }
        tx.commit();
        confirmed = std::max(previous, latest);
    }
};
struct Work {
    V port, decide, fault;
    std::map<std::string, Task> tasks;
    std::vector<Schedule> schedules;
    size_t width;
    int64_t attempts, lease;
    bool until_empty;
    Work(const V& q, const V& request, Site site) : port(q) {
        require(handle<db::Port>(q)->role == db::Role::queue, "expected a queue grant");
        auto options = apply(field(request, "bind"), field(request, "spec"), site);
        width = count(field(options, "limit"));
        attempts = index(field(options, "attempts"));
        lease = index(field(options, "lease"));
        until_empty = truth(field(options, "untilEmpty"));
        decide = field(options, "decide");
        fault = field(options, "fault");
        require(width && width <= 64 && attempts > 0 && attempts <= 1000, "invalid worker budget");
        auto add = [&](const Task& t) {
            require(t.run.kind == Kind::verb, "task needs a handler");
            auto [it, inserted] = tasks.emplace(t.name, t);
            if (!inserted)
                require(it->second.version == t.version && it->second.identity == t.identity,
                        "incompatible task bindings");
        };
        for (auto& data : items(field(options, "tasks"))) {
            if (has(data, "period")) {
                schedules.emplace_back(data);
                add(schedules.back().task);
            } else {
                Task t(data);
                require(!tasks.contains(t.name), "duplicate task");
                add(t);
            }
        }
    }
    void schedule(Site site) {
        auto current = now();
        for (auto& s : schedules)
            s.tick(port, current, site);
    }
};
struct Delivery {
    std::string state = "quarantined";
    std::string reason = "unknownTask";
    int64_t delay = 0;
};
Delivery deliver(const Work& work, const Job& job, Site site) {
    auto task = work.tasks.find(job.name);
    if (task == work.tasks.end())
        return {};
    auto& t = task->second;
    if (job.version != t.version || job.identity != t.identity || !t.accepts(job.payload))
        return {"quarantined", "incompatibleVersion"};
    if (job.attempt > work.attempts)
        return {"quarantined", "exhausted"};
    auto message = record({{"id", text(job.id)},
                           {"key", job.key},
                           {"payload", job.payload},
                           {"attempt", integer(job.attempt)},
                           {"fence", integer(job.fence)}});
    std::atomic<bool> lost{};
    std::stop_source cancel;
    std::stop_callback parent(context.stop, [&] { cancel.request_stop(); });
    Context local = context;
    local.stop = cancel.get_token();
    local.ready = {};
    Enter enter(local);
    std::jthread heartbeat([&](std::stop_token ending) {
        Enter child(local);
        std::mutex guard;
        std::condition_variable_any wake;
        std::unique_lock lock(guard);
        while (!ending.stop_requested()) {
            wake.wait_for(lock, ending, nanoseconds(work.lease / 3), [] { return false; });
            if (ending.stop_requested())
                break;
            try {
                if (renew(work.port, job, work.lease))
                    continue;
            } catch (...) {
            }
            lost = true;
            cancel.request_stop();
            break;
        }
    });
    Delivery result;
    try {
        V next;
        const auto attempt = integer(job.attempt);
        try {
            auto reply = run(t.run, message, site);
            next = apply(work.decide, attempt, reply, site);
        } catch (const Cancelled&) {
            throw;
        } catch (...) {
            next = apply(work.fault, attempt, site);
        }
        result = {string(field(next, "state")), string(field(next, "reason")), index(field(next, "delay"))};
    } catch (const Cancelled&) {
        result = {"lost", "cancelled"};
    }
    heartbeat.request_stop();
    heartbeat.join();
    if (lost || context.stop.stop_requested())
        return {"lost", "leaseLost"};
    return result;
}
struct Report {
    std::atomic<size_t> completed{}, retried{}, quarantined{}, lost{};
    std::mutex guard;
    std::string failure;
    Strings uncertain;
    void fail(const std::string& kind) {
        std::lock_guard lock(guard);
        if (failure.empty())
            failure = kind;
    }
    void unconfirmed(const std::string& id) {
        ++lost;
        std::lock_guard lock(guard);
        if (uncertain.size() < 1024)
            uncertain.push_back(id);
    }
    V result() {
        return tag(failure.empty() ? "stopped" : "failed",
                   record({{"completed", natural(completed.load())},
                           {"retried", natural(retried.load())},
                           {"quarantined", natural(quarantined.load())},
                           {"lost", natural(lost.load())},
                           {"uncertain", texts(uncertain)},
                           {"reason", text(failure)}}));
    }
};
V execute(Work work, Site site) {
    {
        db::Access access(work.port);
        access.db().query("SELECT id FROM hap_jobs LIMIT 0");
    }
    work.schedule(site);
    Report report;
    std::stop_source cancel;
    std::stop_callback parent(context.stop, [&] { cancel.request_stop(); });
    auto local = context;
    local.stop = cancel.get_token();
    local.ready = {};
    auto worker = [&](size_t i) {
        Enter enter(local);
        try {
            auto next_tick = Monotonic::now() + milliseconds(100);
            while (!stopping()) {
                Scope frame;
                if (!i && !work.until_empty && Monotonic::now() >= next_tick) {
                    work.schedule(site);
                    next_tick = Monotonic::now() + milliseconds(100);
                }
                auto job = claim(work.port, work.lease);
                if (!job) {
                    if (work.until_empty)
                        break;
                    wait_stop(milliseconds(40));
                    continue;
                }
                try {
                    auto reply = deliver(work, *job, site);
                    if (reply.state == "lost" ||
                        !finish(work.port, *job, reply.state, reply.delay, reply.reason)) {
                        report.unconfirmed(job->id);
                    } else if (reply.state == "done")
                        ++report.completed;
                    else if (reply.state == "ready")
                        ++report.retried;
                    else
                        ++report.quarantined;
                } catch (...) {
                    report.unconfirmed(job->id);
                    throw;
                }
            }
        } catch (const Cancelled&) {
        } catch (const db::Error& e) {
            report.fail(e.kind);
            cancel.request_stop();
        } catch (...) {
            report.fail("workerFault");
            cancel.request_stop();
        }
    };
    {
        std::vector<std::jthread> workers;
        try {
            for (size_t i = 1; i < work.width; ++i)
                workers.emplace_back(worker, i);
            ready();
            worker(0);
        } catch (...) {
            cancel.request_stop();
            throw;
        }
    }
    return report.result();
}
void preflight(const V& port, const V& options, Site site) {
    (void)Work(port, options, site);
}
} // namespace
} // namespace hap::rt::lib::jobs
namespace hap::rt::lib {
HAP_RUNNER(queue,Work, jobs::preflight) {
    return db::guarded([&] { return jobs::execute(jobs::Work(a, b, site), site); });
}
} // namespace hap::rt::lib

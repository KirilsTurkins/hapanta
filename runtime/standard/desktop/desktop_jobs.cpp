#include "standard/desktop/desktop.hpp"

namespace hap::rt::lib::ui {
void Job::execute() {
    Scope scope;
    try {
        context.poll();
        result = perform(task, "desktop work");
    } catch (const Cancelled&) {
        result = outcome("cancelled");
    } catch (const std::exception&) {
        result = outcome("failed");
    }
    complete.store(true, std::memory_order_release);
}
void Machine::launch(const std::string& window, const V& description) {
    auto key = string(field(description, "key"));
    require(!key.empty() && key.size() <= 256, "invalid work key");
    require(jobs.size() < 64, "desktop task limit");
    for (auto& pending : jobs)
        require(pending->cancelled || pending->key != key, "duplicate active work key");
    auto job = std::make_shared<Job>();
    job->key = key;
    job->window = window;
    job->task = field(description, "work");
    job->done = field(description, "done");
    require(job->task.kind == Kind::request && !job->task.form && job->done.kind == Kind::verb,
            "expected deferred work and an event builder");
    // A replacement only needs to suppress older pending completions.
    // The live host must not remember every key it has ever run.
    for (auto& pending : jobs)
        if (pending->key == key)
            pending->retired = true;
    jobs.push_back(job);
    if (trace) {
        job->generation = ++trace_generation[key];
        note("scheduled", record({{"key", text(key)}, {"generation", natural(job->generation)}}));
        return; // Fixture advances its own deterministic completion queue.
    }
    auto child = context;
    child.stop = job->stop.get_token();
    child.ready = {};
    auto current = interaction;
    job->worker = std::jthread([work = job.get(), child, current] {
        Enter enter(child);
        Gesture gesture(current);
        work->execute();
    });
}
void Machine::cancel(std::string key) {
    for (auto& job : jobs)
        if (job->key == key && !job->cancelled) {
            job->cancelled = true;
            job->stop.request_stop();
            if (trace)
                note("cancel", text(key));
        }
}
bool Machine::terminal(const std::string& key) {
    for (auto it = jobs.begin(); it != jobs.end(); ++it) {
        auto job = *it;
        if (!key.empty() && key != job->key)
            continue;
        if (trace && !job->complete.load()) {
            Enter child(context);
            context.stop = job->stop.get_token();
            context.ready = {};
            job->execute();
        }
        if (!job->complete.load(std::memory_order_acquire))
            continue;
        if (job->worker.joinable())
            job->worker.join();
        jobs.erase(it);
        auto retired = job->retired || std::none_of(windows.begin(), windows.end(), [&](auto& w) {
                           return w->key == job->window;
                       });
        if (trace)
            note(retired ? "retired" : "completed", record({{"key", text(job->key)},
                                                            {"generation", natural(job->generation)},
                                                            {"reply", job->result}}));
        if (!retired) {
            Gesture none(nullptr);
            auto event = apply(job->done, job->result, site);
            dispatch(job->window, event);
        }
        return true;
    }
    return false;
}
void Machine::shutdown() {
    for (auto& job : jobs)
        job->stop.request_stop();
    for (auto& job : jobs) {
        if (job->worker.joinable())
            job->worker.join();
        if (trace)
            note("joined", text(job->key));
    }
    jobs.clear();
    trace_generation.clear();
}
Machine::~Machine() {
    trace.reset();
    shutdown();
}
} // namespace hap::rt::lib::ui

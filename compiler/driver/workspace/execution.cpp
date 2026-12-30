#include "driver/workspace/cache.hpp"

#include "workspace/guard.hpp"
#include "workspace/project.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <thread>

namespace hap::driver::workspaces {
namespace {
using Clock = std::chrono::steady_clock;
uint64_t elapsed(Clock::time_point start) {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count());
}

class Executor {
    const Options& options;
    fs::path directory;
    std::unique_ptr<workspace::BuildSession> session;
    std::unique_ptr<Cache> cache = std::make_unique<Cache>();
    std::vector<Work> work;
    bool stopped = false;
    size_t next_report = 0;
    std::vector<bool> finished;

    void completed(size_t index) {
        if (work[index].code && !options.keep_going)
            stopped = true;
        if (options.json || options.plan)
            return;
        // Only emit a complete prefix, so parallel logs stay in plan order.
        finished[index] = true;
        while (next_report < work.size() && finished[next_report]) {
            progress(session->graph.local, work, next_report, false);
            work[next_report].log.clear();
            ++next_report;
        }
    }

    bool blocked(Work& item) const {
        for (const auto i : item.step.needs)
            if (work[i].code || work[i].status == "skipped") {
                item.status = "skipped";
                item.reason = work[i].step.barrier() ? work[i].reason
                                                     : "prerequisite failed: " + work[i].step.action + " " +
                                                           work[i].step.package;
                return true;
            }
        if (stopped) {
            item.status = "skipped";
            item.reason = "stopped after failure";
            return true;
        }
        return false;
    }

    void reload() {
        // A generator can change sources or resources. Reopen them only
        // after every earlier worker has finished. Never let a task change
        // the approved recipe, package boundaries or permissions mid-build.
        auto next = std::make_unique<workspace::BuildSession>(directory);
        const auto& graph = session->graph.local;
        const auto& fresh = next->graph.local;
        auto unchanged = [&](const fs::path& file) {
            return session->sources.source(file).text == next->sources.source(file).text;
        };
        if (graph.file != fresh.file || !unchanged(graph.file) ||
            session->graph.external.pins != next->graph.external.pins ||
            graph.packages.size() != fresh.packages.size())
            throw std::invalid_argument("workspace changed during run task. Review the build plan and retry");
        for (const auto& [name, package] : graph.packages) {
            const auto found = fresh.packages.find(name);
            if (found == fresh.packages.end() || package.directory != found->second.directory ||
                !unchanged(package.directory / "package.hap"))
                throw std::invalid_argument("package changed during run task: " + name);
        }
        const auto steps = dist::plan(fresh, options.selection, next->sources);
        if (!std::ranges::equal(steps, work, {}, std::identity{}, &Work::step))
            throw std::invalid_argument(
                "targets changed during run task. Declare generated tests in package.hap");
        session = std::move(next);
        cache = std::make_unique<Cache>();
    }

    void perform_one(Work& item) {
        if (item.step.barrier())
            return;
        const auto start = Clock::now();
        try {
            perform(*session, *cache, options, item);
            if (item.step.action == "run" && !options.plan)
                reload();
        } catch (const Diagnostic& e) {
            item.diagnostic = e;
            failed(item, e);
        } catch (const std::exception& e) {
            failed(item, e);
        }
        if (!options.plan)
            item.milliseconds = elapsed(start);
    }

    void failed(Work& item, const std::exception& error) {
        item.code = 1;
        item.status = "failed";
        item.error = error.what();
        // Even a failed tool could have changed the workspace. Do not
        // use an old source snapshot if the new one cannot be admitted.
        if (item.step.action == "run")
            stopped = true;
    }

    // Only the ready queue and completion counters are shared scheduler
    // state. Compilers run outside the mutex and each writes its own report.
    void batch(size_t first, size_t last) {
        const auto count = last - first;
        if (!count)
            return;
        const auto jobs = std::min<size_t>(count, options.jobs);
        if (jobs == 1) {
            for (size_t i = first; i < last; ++i) {
                if (!blocked(work[i]))
                    perform_one(work[i]);
                completed(i);
            }
            return;
        }
        std::mutex mutex;
        std::condition_variable changed;
        std::set<size_t> ready;
        std::vector<size_t> waiting(count);
        std::vector<std::vector<size_t>> children(count);
        size_t remaining = count;
        for (size_t i = first; i < last; ++i) {
            for (auto parent : work[i].step.needs)
                if (parent >= first) {
                    children[parent - first].push_back(i);
                    ++waiting[i - first];
                }
            if (!waiting[i - first])
                ready.insert(i);
        }
        auto worker = [&] {
            std::unique_lock lock(mutex);
            while (remaining) {
                changed.wait(lock, [&] { return !ready.empty() || !remaining; });
                if (!remaining)
                    break;
                const auto i = *ready.begin();
                ready.erase(ready.begin());
                if (!blocked(work[i])) {
                    lock.unlock();
                    perform_one(work[i]);
                    lock.lock();
                }
                completed(i);
                for (const auto next : children[i - first])
                    if (--waiting[next - first] == 0)
                        ready.insert(next);
                --remaining;
                changed.notify_all();
            }
        };
        std::vector<std::jthread> workers;
        for (size_t j = 1; j < jobs; ++j)
            workers.emplace_back(worker);
        worker();
    }

  public:
    Executor(const fs::path& root, const Options& request)
        : options(request), directory(root), session(std::make_unique<workspace::BuildSession>(root)) {
        const auto& graph = session->graph.local;
        auto steps = dist::plan(graph, options.selection, session->sources);
        // An aggregate or prerequisite must never inherit the caller's capabilities.
        const bool configure = !options.run_arguments.empty() || !options.run_grants.empty();
        const auto& targets = options.selection.targets;
        if (configure && (targets.size() != 1 || !graph.tasks.contains(targets.front()) ||
                          graph.tasks.at(targets.front()).action != "run"))
            throw std::invalid_argument("--grant and -- arguments require one explicit run target");
        work.reserve(steps.size());
        size_t number = 0;
        for (auto& step : steps) {
            if (step.action == "run" && !options.allow_run && !options.plan)
                throw std::invalid_argument("task " + step.tasks.front() + " runs " + step.package +
                                            ". Review --plan, then pass --allow-run");
            auto& item = work.emplace_back();
            item.step = std::move(step);
            if (item.step.barrier())
                continue;
            item.number = ++number;
            const auto& package = graph.packages.at(item.step.package);
            destinations(directory, package, item);
            if (item.step.action == "run") {
                item.arguments = item.step.arguments;
                std::set<std::string> overrides;
                if (configure && item.step.tasks.front() == targets.front()) {
                    item.arguments.insert(item.arguments.end(), options.run_arguments.begin(),
                                          options.run_arguments.end());
                    item.explicit_grants = options.run_grants;
                    for (const auto& grant : item.explicit_grants) {
                        auto role = grant.substr(0, grant.find('='));
                        if (role.empty() || !overrides.insert(role).second)
                            throw std::invalid_argument("empty or duplicate run grant");
                        item.grants.push_back(role);
                    }
                }
                const auto profile = workspace::launch_profile(package.directory, &session->sources);
                for (const auto& role : profile.grants) {
                    if (overrides.contains(utf8(fs::path(role))))
                        continue;
                    if (role == L"files")
                        item.grants.push_back("files=" + (profile.files.empty()
                                                              ? "read:" + utf8(package.directory / "input")
                                                              : utf8(fs::path(profile.files))));
                    else
                        item.grants.push_back(utf8(fs::path(role)));
                }
            }
        }
    }

    int run(Clock::time_point start) {
        std::optional<dist::Guard> guard;
        if (!options.plan && std::ranges::any_of(work, [](const Work& item) {
                return !item.receipt.empty() || item.step.action == "run";
            }))
            guard.emplace(directory, dist::Guard::Operation::build);
        validate_outputs(directory, work, options.force);
        finished.resize(work.size());
        size_t first = 0;
        for (size_t i = 0; i < work.size(); ++i) {
            auto& item = work[i];
            if (item.step.action != "run")
                continue;
            batch(first, i);
            if (!blocked(item))
                perform_one(item);
            completed(i);
            first = i + 1;
            if (options.plan) {
                // A tool can create a previously missing input or invalidate
                // a cached one. Never claim a hit across this boundary.
                for (size_t j = first; j < work.size(); ++j) {
                    work[j].status = "planned";
                    work[j].reason = work[j].step.action == "run" ? "requires --allow-run" : "after run task";
                }
                first = work.size();
                break;
            }
        }
        batch(first, work.size());
        return report(session->graph.local, options, work, elapsed(start));
    }
};
} // namespace

int execute(const fs::path& directory, const Options& options) {
    const auto start = Clock::now();
    if (options.list || options.clean) {
        const auto graph = dist::discover(directory);
        if (options.list)
            return list(graph, options.json);
        const auto& profile = options.selection.profile;
        if (!dist::builtin_profile(profile) && !graph.profiles.contains(profile))
            throw std::invalid_argument("unknown build profile " + profile);
        std::optional<dist::Guard> guard;
        if (!options.plan && fs::exists(directory / ".hapanta"))
            guard.emplace(directory, dist::Guard::Operation::build);
        const auto items = clean(graph, options);
        return report(graph, options, items, elapsed(start));
    }
    return Executor(directory, options).run(start);
}
} // namespace hap::driver::workspaces

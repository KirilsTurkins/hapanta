#include "standard/application/lifecycle.hpp"
#include "standard/data/exports.hpp"
#include "standard/data/providers.hpp"
#include "standard/security/grant.hpp"
#ifdef _WIN32
#include "standard/desktop/windows.hpp"
#else
#include <csignal>
#include <semaphore.h>
#endif

#include <condition_variable>
#include <set>
#include <thread>

namespace hap::rt::lib {
namespace {
using namespace std::chrono;
#ifdef _WIN32
std::atomic<HANDLE> shutdown_event{};
std::atomic<DWORD> interrupt_code{CTRL_C_EVENT};
BOOL WINAPI interrupt(DWORD code) {
    if (code != CTRL_C_EVENT && code != CTRL_BREAK_EVENT)
        return FALSE;
    interrupt_code.store(code);
    auto signal = shutdown_event.load();
    return signal && SetEvent(signal);
}
struct Lifetime {
    NativeHandle signal{CreateEventW(nullptr, TRUE, FALSE, nullptr)};
    Lifetime() {
        require(static_cast<bool>(signal), "host stop event unavailable");
        shutdown_event.store(signal.value);
        if (!SetConsoleCtrlHandler(interrupt, TRUE) && GetLastError() != ERROR_INVALID_HANDLE) {
            shutdown_event.store(nullptr);
            throw std::invalid_argument("host stop handler unavailable");
        }
    }
    ~Lifetime() {
        SetConsoleCtrlHandler(interrupt, FALSE);
        shutdown_event.store(nullptr);
    }
};
Lifetime& lifetime() {
    static Lifetime host;
    return host;
}
struct Listener final : Opaque {
    NativeHandle event;
    explicit Listener(const std::string& value) {
        if (value.empty()) {
            lifetime();
            return;
        }
        require(value.starts_with("event:") && value.size() > 6,
                "expected event:name or a bare lifecycle grant");
        event = NativeHandle(OpenEventW(SYNCHRONIZE, FALSE, wide(value.substr(6)).c_str()));
        require(static_cast<bool>(event), "cannot open the host stop event");
    }
    std::atomic<bool> observed{};
    bool signalled() {
        if (event && WaitForSingleObject(event.value, 0) == WAIT_OBJECT_0)
            observed = true;
        return observed;
    }
};
bool host_stopping() {
    return WaitForSingleObject(lifetime().signal.value, 0) == WAIT_OBJECT_0;
}
void wait_host(milliseconds delay) {
    WaitForSingleObject(lifetime().signal.value, static_cast<DWORD>(delay.count()));
}
#else
// The signal handler touches only a lock-free atomic. All runtime work,
// including cancellation and reverse-order draining, runs on normal threads.
static_assert(std::atomic<int>::is_always_lock_free);
std::atomic<int> interrupt_code{};
void interrupt(int code) {
    interrupt_code.store(code, std::memory_order_relaxed);
}
struct Lifetime {
    struct sigaction previous[3]{};
    static constexpr int watched[]{SIGINT, SIGTERM, SIGQUIT};
    size_t installed = 0;
    void restore() noexcept {
        while (installed) {
            --installed;
            sigaction(watched[installed], &previous[installed], nullptr);
        }
    }
    Lifetime() {
        struct sigaction action{};
        sigemptyset(&action.sa_mask);
        action.sa_handler = interrupt;
        action.sa_flags = SA_RESTART;
        for (int code : watched) {
            if (sigaction(code, &action, &previous[installed])) {
                restore();
                throw std::invalid_argument("host stop handler unavailable");
            }
            ++installed;
        }
    }
    ~Lifetime() {
        restore();
    }
};
Lifetime& lifetime() {
    static Lifetime events;
    return events;
}
bool host_stopping() {
    lifetime();
    return interrupt_code.load(std::memory_order_relaxed) != 0;
}
void wait_host(milliseconds delay) {
    if (!host_stopping())
        std::this_thread::sleep_for(delay);
}
struct Listener final : Opaque {
    sem_t* event = SEM_FAILED;
    std::atomic<bool> observed{};
    explicit Listener(const std::string& value) {
        lifetime();
        if (value.empty())
            return;
        require(value.starts_with("event:") && value.size() > 6,
                "expected event:name or a bare lifecycle grant");
        auto name = value.substr(6);
        if (name.front() != '/')
            name.insert(0, "/");
        require(name.size() > 1 && name.find('/', 1) == name.npos && name.find('\0') == name.npos,
                "invalid stop event");
        event = sem_open(name.c_str(), 0);
        require(event != SEM_FAILED, "cannot open the host stop event");
    }
    ~Listener() {
        if (event != SEM_FAILED)
            sem_close(event);
    }
    bool signalled() {
        if (!observed && event != SEM_FAILED && !sem_trywait(event))
            observed = true;
        return observed;
    }
};
#endif
struct Part {
    std::string name;
    V work, outcome;
    bool started = false, running = false, done = false;
};
struct Supervisor {
    std::vector<Part> parts;
    std::mutex guard;
    std::condition_variable changed;
    std::stop_source drain, cancel;
    bool shutdown = false;
    size_t finished = 0;
    std::string cause;
    nanoseconds grace;
    Site site;
    Supervisor(const V& options, Site where) : grace(interval(field(options, "drain"))), site(where) {
        std::set<std::string> seen;
        for (auto& p : items(field(options, "parts"))) {
            auto name = string(field(p, "name"));
            auto work = field(p, "work");
            require(!name.empty() && seen.insert(name).second && name.size() <= 128,
                    "invalid component name");
            require(work.kind == Kind::request && work.scalar() && !work.form,
                    "expected a component request");
            parts.push_back(Part{name, work, lib::outcome("notStarted")});
        }
        require(parts.size() && parts.size() <= 64, "expected one to 64 parts");
    }
    void child(Part& p, Context local) {
        local.ready = [&] {
            std::lock_guard lock(guard);
            p.running = true;
            changed.notify_all();
        };
        Enter entering(std::move(local));
        Scope frame;
        V result;
        try {
            if (!p.work.get<Closure>()->prepare)
                ready();
            result = perform(p.work, site);
        } catch (const Cancelled&) {
            result = outcome("cancelled");
        } catch (...) {
            result = outcome("fault");
        }
        std::lock_guard lock(guard);
        p.outcome = std::move(result);
        ++finished;
        p.done = true;
        if (cause.empty() && !has(p.outcome, "stopped") &&
            !(has(p.outcome, "cancelled") && (shutdown || stopping())))
            cause = p.name;
        shutdown = true;
        changed.notify_all();
    }
    V run_all() {
        for (auto& p : parts) {
            auto& prepare = p.work.get<Closure>()->prepare;
            if (!prepare)
                continue;
            try {
                prepare(site);
            } catch (...) {
                return tag("failed", record({{"cause", text(p.name)}, {"stage", text("preflight")}}));
            }
        }
        Context local = context;
        local.stop = cancel.get_token();
        local.drain = drain.get_token();
        std::vector<std::jthread> threads;
        threads.reserve(parts.size());
        std::unique_lock lock(guard);
        try {
            for (auto& p : parts) {
                if (shutdown || stopping())
                    break;
                threads.emplace_back([this, &p, local] { child(p, local); });
                p.started = true;
                while (!p.running && !shutdown && !stopping())
                    changed.wait_for(lock, milliseconds(10));
            }
            ready();
            while (!shutdown && !stopping())
                changed.wait_for(lock, milliseconds(10));
        } catch (...) {
            cause = "startup";
        }
        shutdown = true;
        lock.unlock();
        drain.request_stop();
        lock.lock();
        auto due = std::min(context.deadline, Monotonic::now() + grace);
        if (!changed.wait_until(lock, due, [&] { return finished == threads.size(); })) {
            if (cause.empty())
                cause = "drainTimeout";
            lock.unlock();
            cancel.request_stop();
        } else
            lock.unlock();
        for (auto it = threads.rbegin(); it != threads.rend(); ++it)
            it->join();
        Cells reports;
        for (auto& p : parts) {
            reports.push_back(
                record({{"name", text(p.name)}, {"started", flag(p.started)}, {"reply", p.outcome}}));
        }
        auto report = record({{"parts", boxed(reports)}, {"cause", text(cause)}});
        return tag(cause.empty() ? "stopped" : "failed", report);
    }
};
} // namespace
nanoseconds interval(const V& arg, int64_t low, int64_t high) {
    int64_t n;
    require(nanos(arg).fits_signed(n) && n >= low && n <= high, "duration outside supported range");
    return nanoseconds(n);
}
bool stopping() {
    return context.stop.stop_requested() || context.drain.stop_requested() ||
           Monotonic::now() >= context.deadline || host_stopping();
}
bool wait_stop(milliseconds timeout) {
    auto due = Monotonic::now() + timeout;
    while (!stopping()) {
        auto now = Monotonic::now();
        if (now >= due)
            return false;
        auto ms = std::min(milliseconds(10), ceil<milliseconds>(due - now));
        wait_host(ms);
    }
    return true;
}
void ready() {
    if (context.ready) {
        auto notify = std::move(context.ready);
        context.ready = {};
        notify();
    }
}
HAP_GRANT(lifecycle) {
    return resource(std::make_shared<Listener>(value));
}
HAP_STD(lifetime,Stop) {
    auto listener = handle<Listener>(a);
    listener->observed = true;
    return outcome("notified");
}
HAP_STD(lifetime,Check) {
    auto listener = handle<Listener>(a);
    if (listener->signalled())
        return tag("signal", text("shutdown"));
    lifetime();
    auto until = Monotonic::now() + milliseconds(count(b));
    for (;;) {
        context.poll();
        if (listener->signalled())
            return tag("signal", text("shutdown"));
        auto remaining = ceil<milliseconds>(until - Monotonic::now()).count();
#ifdef _WIN32
        auto state = WaitForSingleObject(lifetime().signal.value,
                                         static_cast<DWORD>(std::clamp<long long>(remaining, 0, 10)));
        if (state == WAIT_OBJECT_0)
            return tag("signal", text(interrupt_code.load() == CTRL_BREAK_EVENT ? "break" : "interrupt"));
        if (state != WAIT_TIMEOUT)
            return outcome("unavailable");
#else
        wait_host(milliseconds(std::clamp<long long>(remaining, 0, 10)));
        auto code = interrupt_code.load(std::memory_order_relaxed);
        if (code)
            return tag("signal", text(code == SIGTERM   ? "shutdown"
                                      : code == SIGQUIT ? "break"
                                                        : "interrupt"));
#endif
        if (remaining <= 0)
            return outcome("timeout");
    }
}
HAP_STD(app,AwaitStop) {
    auto listener = handle<Listener>(a);
    require(b.kind == Kind::unit, "AwaitStop expects unit");
    ready();
    while (!listener->signalled() && !wait_stop(milliseconds(20))) {
    }
    return outcome("stopped");
}
HAP_STD(app,Supervise) {
    return Supervisor(b, site).run_all();
}
} // namespace hap::rt::lib

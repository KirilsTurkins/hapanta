#include "standard/data/providers.hpp"
#include "standard/data/scope.hpp"
#include "core/immediate_call.hpp"
#include "values/port.hpp"

#include <algorithm>
#include <exception>

namespace hap::rt::lib {
namespace {
struct Monitor {
    TaskEvent changed;
    uint64_t generation = 0;
};
struct Access {
    std::mutex guard;
    bool live = true;
    V resource;
    V operation;
    std::unique_ptr<Monitor> monitor;
};

V method(const V& options, const char* key, bool dyadic) {
    auto fn = field(options, key);
    require(!fn.form && fn.scalar() && fn.kind == Kind::verb, "a resource method must be a verb");
    const auto& closure = *fn.get<Closure>();
    if (!closure.operation) {
        bool ok = false;
        for (auto& rule : closure.rules)
            ok |= rule.dyad == dyadic;
        require(ok, "wrong resource method valence");
    }
    return fn;
}

// Run a pure transition while the state is stable. A sleeping operation
// owns no snapshot and releases the mutex. It must inspect the current
// state again after another worker publishes, never reuse an old reply.
V transition(Access& state, const V& message, Site site) {
    auto& monitor = *state.monitor;
    std::unique_lock lock(state.guard);
    for (;;) {
        require(state.live, "borrowed capability used outside its scope");
        context.poll();
        auto answer = apply(state.operation, state.resource, message, site);
        require(answer.scalar() && !answer.form && answer.kind == Kind::record,
                "a monitor step must return a reply or wait");
        const auto& fields = answer.get<Fields>();
        if (auto wait = fields.find("wait"); wait != fields.end()) {
            require(fields.size() == 1 && wait->second.scalar() && !wait->second.form &&
                        wait->second.kind == Kind::unit,
                    "a waiting step must return ⟨wait: ⟨⟩⟩");
            const auto prior = monitor.generation;
            monitor.changed.wait(lock, [&] { return !state.live || monitor.generation != prior; });
            continue;
        }
        auto reply = fields.find("reply");
        auto next = fields.find("next");
        require(reply != fields.end() && fields.size() == (next == fields.end() ? 1u : 2u),
                "a monitor step must return reply and optionally next");
        if (next == fields.end())
            return reply->second;
        require(!next->second.form, "a monitor state must be concrete");
        // Prepare both copies before the commit. No allocation, callback
        // or cancellation check can fail between publication and wakeup.
        V result = reply->second, value = next->second;
        context.poll();
        std::swap(state.resource, value);
        ++monitor.generation;
        monitor.changed.notify_all();
        lock.unlock();
        return result;
    }
}

template <class Action> auto use(Access& slot, Action action) {
    std::unique_lock lock(slot.guard, std::try_to_lock);
    require(lock.owns_lock(), "borrowed capability already in use");
    require(slot.live, "borrowed capability used outside its scope");
    context.poll();
    return action();
}

V port(const std::shared_ptr<Access>& state) {
    // Even an unperformed request can outlive the client. A weak
    // reference prevents it from retaining the resource after close.
    auto acquire = [ref = std::weak_ptr(state)] {
        auto slot = ref.lock();
        require(slot != nullptr, "borrowed capability used outside its scope");
        return slot;
    };
    return tag("use",
               transient::port(
                   [acquire](P left, P right, Site site) {
                       auto slot = acquire();
                       require(!left && right, "a borrowed operation accepts one argument");
                       if (slot->monitor)
                           return transition(*slot, *right, site);
                       return use(*slot, [&] {
                           Scope scope;
                           return invoke_now(&slot->operation, &slot->resource, right, site, site,
                                             ReplyMode::either);
                       });
                   },
                   [acquire](transient::Word message, transient::Space& space, Site site) -> transient::Word {
                       auto slot = acquire();
                       if (slot->monitor)
                           return 0;
                       return use(*slot, [&] {
                           Scope scope;
                           // Pin both inputs for the lifetime of a borrowed reply.
                           // Neither the lock nor the lease escapes this call.
                           auto op = keep(slot->operation);
                           auto resource = keep(slot->resource);
                           auto answer = transient::request(
                               transient::borrow(op), transient::borrow(resource), message, space, site);
                           if (answer)
                               scope.mark = arena.values.size();
                           return answer;
                       });
                   }));
}
} // namespace

// Test clocks can be simulated. The harness must still cap the actual
// time spent inside a request, without granting it a readable clock.
HAP_STD(scope,Bound) {
    auto ms = count(a);
    require(ms <= 86400000, "test deadline exceeds one day");
    Context inner = context;
    inner.deadline = std::min(inner.deadline, Monotonic::now() + std::chrono::milliseconds(ms));
    Enter timed(std::move(inner));
    context.poll();
    auto reply = perform(b, site);
    context.poll();
    return reply;
}

HAP_STD(scope,Bracket) {
    // Resolve every method before the acquisition can have an effect.
    auto state = std::make_shared<Access>();
    if (has(b, "step")) {
        require(!has(b, "use"), "a resource cannot specify both use and step");
        state->operation = method(b, "step", true);
        const auto& closure = *state->operation.get<Closure>();
        require(!closure.request && std::none_of(closure.rules.begin(), closure.rules.end(),
                                                 [](const Rule& rule) { return rule.effect; }),
                "a monitor step must be pure");
        state->monitor = std::make_unique<Monitor>();
    } else
        state->operation = method(b, "use", true);
    auto client = method(b, "run", false);
    auto finish = has(b, "finish") ? method(b, "finish", true) : V{};
    auto release = method(b, "release", false);
    auto borrowed = port(state);
    context.poll();
    auto acquired = perform(a, site);
    if (!has(acquired, "opened") || acquired.get<Fields>().size() != 1)
        return tag("unopened", std::move(acquired));
    state->resource = field(acquired, "opened");

    V reply, closed;
    std::exception_ptr failure;
    try {
        context.poll();
        reply = run(client, borrowed, site);
    } catch (...) {
        failure = std::current_exception();
    }
    {
        std::lock_guard lock(state->guard);
        state->live = false;
        if (state->monitor)
            state->monitor->changed.notify_all();
    }
    try {
        // A successful client can request a commit. Its borrowed access
        // is already revoked. Keep cancellation active until release.
        if (!failure && finish.kind != Kind::any) {
            context.poll();
            reply = run(finish, state->resource, reply, site);
        }
    } catch (...) {
        failure = std::current_exception();
    }
    try {
        // The enclosing deadline must not prevent release from starting.
        // Restore the original context even if cleanup itself faults.
        auto cleanup = context;
        cleanup.stop = {};
        cleanup.deadline = Monotonic::time_point::max();
        cleanup.logical_end.reset();
        cleanup.workers.reset();
        Enter enter(std::move(cleanup));
        closed = run(release, state->resource, site);
    } catch (...) {
        if (!failure)
            throw;
    }
    if (failure)
        std::rethrow_exception(failure);
    return record({{"reply", std::move(reply)}, {"close", std::move(closed)}});
}
} // namespace hap::rt::lib

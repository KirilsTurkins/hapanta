#include "core/algorithm.hpp"
#include "core/immediate_call.hpp"
#include "core/poll.hpp"
#include "core/shared.hpp"
#include "values/port.hpp"
#include "values/snapshot.hpp"

#include <algorithm>
#include <atomic>

namespace hap::rt {
namespace {
// A private transition may itself perform effects. A retry or a second
// consumer must never replay it. In particular a recursive invocation
// through the message must fail without trying to lock its own mutex.
struct Private {
    transient::Snapshot state;
    V step;
    std::atomic_flag busy{};

    Private(V seed, V transition) : state(std::move(seed)), step(std::move(transition)) {}

    template <class Action> auto guarded(Action action) {
        if (busy.test_and_set(std::memory_order_acquire))
            throw std::invalid_argument("stateful verb already in use");
        struct Release {
            std::atomic_flag& flag;
            ~Release() {
                flag.clear(std::memory_order_release);
            }
        } release{busy};

        if (poll_tasks)
            poll_tasks();
        return action();
    }

    static void validate(bool reply, bool next, size_t count) {
        if (!reply || count != (next ? 2u : 1u))
            throw std::invalid_argument("a stateful step must return reply and optionally next");
    }
    V commit(const V& result) {
        if (result.form || !result.scalar() || result.kind != Kind::record)
            throw std::invalid_argument("a stateful step must return reply and optionally next");
        const auto& fields = result.get<Fields>();
        auto reply = fields.find("reply"), next = fields.find("next");
        validate(reply != fields.end(), next != fields.end(), fields.size());
        V answer = reply->second;
        if (next != fields.end())
            state.replace(next->second);
        return answer;
    }
    transient::Word apply(transient::Word message, transient::Space& space, Site site) {
        using namespace transient;
        Scope scope;
        // The reply may be a slice of the old state or the old state
        // itself. Give it a stable address before replacing the slot.
        auto prior = state.lend(space);
        if (!prior)
            return 0;
        auto result = transition(&step, prior, message, space, site);
        if (!result)
            return 0;
        Word answer;
        if (auto ordinary = handle(result)) {
            answer = borrow(keep(commit(*ordinary)));
        } else {
            auto fields = object(result, Layout::fields);
            if (!fields || is_form(result) != no)
                throw std::invalid_argument("a stateful step must return reply and optionally next");
            answer = field_value(result, "reply");
            auto next = field_value(result, "next");
            validate(answer != 0, next != 0, fields->size);
            if (next)
                state.replace(next, prior);
        }
        scope.mark = arena.values.size();
        return answer;
    }
};
} // namespace

HAP_ENTRY P hp_stateful(P seed, P step, P, Site site) {
    return result(site, [&] {
        if (step->form || step->kind != Kind::verb || !step->scalar())
            throw std::invalid_argument("dyadic ⍠ requires a step verb");
        const auto& fn = *step->get<Closure>();
        if (!fn.operation &&
            std::none_of(fn.rules.begin(), fn.rules.end(), [](const Rule& r) { return r.dyad; }))
            throw std::invalid_argument("a stateful step takes state and message");
        if (!publication_data(*seed))
            throw std::invalid_argument("a stateful verb can retain only immutable data");
        auto slot = std::make_shared<Private>(*seed, *step);
        return transient::port(
            [slot](P left, P right, Site where) {
                check_effect();
                if (left || !right)
                    throw std::invalid_argument("a stateful verb takes one message");
                return slot->guarded([&] {
                    return slot->commit(invoke_now(&slot->step, &slot->state.owned(), right, where, where,
                                                   ReplyMode::either));
                });
            },
            [slot](transient::Word message, transient::Space& space, Site where) {
                check_effect();
                return slot->guarded([&] { return slot->apply(message, space, where); });
            });
    });
}
} // namespace hap::rt

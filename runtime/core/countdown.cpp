#include "core/algorithm.hpp"
#include "core/fixed.hpp"
#include "core/poll.hpp"
#include "core/slice.hpp"
#include "common/recurrence.hpp"

namespace hap::rt {
HAP_ENTRY P hp_countdown_kernel(P fn, CountLoop kernel, unsigned descriptor, Site site) {
    auto f = std::make_shared<Callable>(*fn->get<Closure>());
    auto& r = f->rules.at(0);
    const auto shape = RecurrenceShape::read(descriptor);
    if (!shape.countdown || shape.scan || !r.lcell || !r.rcell || r.effect || r.returns.form ||
        !r.left.scalar() || !r.right.scalar() || spelling(r.left.kind) != scalar_name(shape.state) ||
        spelling(r.right.kind) != scalar_name(shape.input))
        fault(site, "inconsistent countdown signature");
    r.counter = kernel;
    return keep(stored(Kind::verb, std::move(f)));
}

// The native loop runs over (stop, first] in descending order. Splitting
// long runs into bounded calls lets a parent task revoke the work without
// a call, stack frame or interrupt branch in the inner loop.
V countdown(const Rule& rule, const V& seed, const V& n, Site site) {
    const auto count = fixed_integer(n);
    if (count.neg())
        return {}; // Leave the original signed guard in charge.
    if (count.zero())
        return seed;
    uint64_t remaining = count.unsigned64(), state = 0;
    const auto* input = input_data(seed);
    auto output = [&] {
        return seed.kind == Kind::flag ? flag(state != 0) : fixed_literal(seed.kind, state);
    };
    constexpr uint64_t interval = 16384;
    while (remaining) {
        const auto stop = poll_tasks && remaining > interval ? remaining - interval : 0;
        const auto failed = rule.counter(input, remaining, &state, stop);
        if (failed) {
            if (failed <= stop || failed > remaining)
                throw std::logic_error("invalid failed iteration");
            // Only replay the failing step, using the original code and
            // sites. The kernel writes the predecessor even on overflow.
            auto previous = output(), position = fixed_literal(n.kind, failed);
            rule.body(environment(&rule.env), &previous, &position, site);
            throw std::logic_error("countdown failure did not reproduce");
        }
        remaining = stop;
        input = &state;
        if (poll_tasks)
            poll_tasks();
    }
    return output();
}
} // namespace hap::rt

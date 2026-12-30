#include "values/invocation.hpp"
#include "common/value_restart.hpp"
#include "common/literal_index.hpp"
#include "common/value_series.hpp"
#include "common/recovery_cost.hpp"
#include "values/fragment.hpp"
#include "values/entry.hpp"
#include "values/port.hpp"
#include "core/algorithm.hpp"
#include "core/poll.hpp"
#include "core/fixed.hpp"

namespace hap::rt::transient {
namespace {
// Both paths keep the owner captured when the request was created.
// Only these ports accept temporary words. Other providers still use
// the normal request ABI, including when a port is passed as a verb.
struct Port {
    Resource owner;
    Operation owned;
    Immediate immediate;

    V operator()(P a, P b, Site site) const {
        check_effect(owner);
        return owned(a, b, site);
    }
};

Word enter(Space& space, Word verb, Method body, Word env, Word a, Word b) {
    return PureCall(space, verb).run(body, env, a, b);
}
} // namespace

HAP_ENTRY Word hp_local_slot(Word prefix, Word value, Word, Space* space, uint64_t layout) {
    const auto index = uint32_t(layout) - 1;
    const auto width = uint32_t(layout >> 32);
    if (!prefix) {
        if (index || !width || width > 32)
            return 0;
        auto items = space->take<Word>(width);
        auto slots = space->take<Slots>();
        if (!items || !slots)
            return 0;
        items[0] = value;
        *slots = {items, 1};
        return space->put(Layout::slots, slots, width);
    }
    const auto node = object(prefix, Layout::slots);
    if (!node || node->size != width || index >= width)
        return 0;
    auto& slots = *static_cast<const Slots*>(node->data);
    if (index != slots.size)
        return 0;
    slots.items[slots.size++] = value;
    return prefix;
}

namespace {
Word closure(Space& space, Method body, Word base, bool dyad) {
    auto rule = space.take<LocalRule>();
    if (!rule)
        return 0;
    *rule = {body, base, dyad};
    return space.put(Layout::closure, rule, 1);
}
Word local_rule(Space& space, Method body, Word env, bool dyad) {
    Word base = 0;
    if (env) {
        auto node = object(env, Layout::slots);
        if (!node)
            return 0;
        const auto slots = static_cast<const Slots*>(node->data);
        if (slots->size != node->size)
            return 0;
        base = reinterpret_cast<Word>(slots->items);
    }
    return closure(space, body, base, dyad);
}
} // namespace
HAP_ENTRY Word hp_local_closure(const Word* slots, const uint8_t* indices, size_t count, Space* space,
                                 Method body, Word dyad) {
    auto items = space->take<Word>(count);
    if (!items)
        return 0;
    for (size_t i = 0; i < count; ++i)
        items[i] = slots[indices[i]];
    return closure(*space, body, reinterpret_cast<Word>(items), dyad != 0);
}
HAP_ENTRY Word hp_local_rule_p(Method body, Word env, Word right, Space* space) {
    return right == wildcard ? local_rule(*space, body, env, false) : 0;
}
HAP_ENTRY Word hp_local_rule_pp(Method body, Word env, Word right, Space* space, Word left) {
    return left == wildcard && right == wildcard ? local_rule(*space, body, env, true) : 0;
}
// Only a single untyped equation can reuse a frame. Check the actual
// selector as well as the lexical target. A value can be overloaded
// before it reaches its first tail call.
static bool accepts_tail(Word verb, bool dyad, bool performed) {
    if (auto local = object(verb, Layout::closure))
        return static_cast<const LocalRule*>(local->data)->dyad == dyad;
    const auto fn = handle(verb);
    if (!fn || fn->kind != Kind::verb || !fn->scalar() || fn->form)
        return false;
    const auto& impl = *fn->get<Closure>();
    if (impl.operation || impl.rules.size() != 1 || impl.cases)
        return false;
    const auto& r = impl.rules.front();
    return r.dyad == dyad && r.effect == performed && !r.residual && !r.literal && !r.lform && !r.rform &&
           !r.returns.form && !r.lcell && !r.rcell && !r.index && !r.counter && !r.kernel && !r.right.form &&
           r.right.kind == Kind::any && (!dyad || (!r.left.form && r.left.kind == Kind::any));
}

// A closed series has no intermediate observation. All updates move in
// one direction, so a representable endpoint proves that every update
// fits. Even the product is formed only after proving it cannot overflow.
static Word solve_series(Series series, Word state, int64_t n, Space& space) {
    auto step = series.step();
    if (series.kind() == Series::triangle || series.kind() == Series::drop_triangle) {
        // Beyond this bound even the most favorable 61-bit starting
        // value cannot bring the result back into the compact range.
        if (n > INT32_MAX)
            return 0;
        step *= n * (n + 1) / 2;
    } else {
        const auto magnitude = step < 0 ? -step : step;
        if ((n | magnitude) > INT32_MAX && magnitude > ((int64_t{1} << 61) - 1) / n)
            return 0;
        step *= n;
    }
    if (series.kind() == Series::drop || series.kind() == Series::drop_triangle) {
        std::string_view bytes;
        if (!byte_span(state, bytes))
            return 0;
        Fragment part{0, bytes.size()};
        if (!part.shorten(step, false))
            return 0;
        return space.span(Layout::bytes, bytes.substr(part.start, part.length));
    }
    int64_t start;
    return number(state, start) ? number_word(start + step) : 0;
}

// Enter once with the original operands. Preserve the regular edge
// when task cancellation needs a poll at each source iteration.
HAP_ENTRY Word hp_local_series(Word plan, Word a, Word b, Space* space) {
    const Series series{plan};
    int64_t n;
    if (!a || !b || !number(series.left() ? a : b, n) || n < 0 || !space->calls_left || poll_tasks ||
        !accepts_tail(space->self, true, false))
        return 0;
    const auto state = series.left() ? b : a;
    if (!n)
        return state;
    auto answer = solve_series(series, state, n, *space);
    if (answer)
        --space->calls_left;
    return answer;
}

// Do not try a prefix of a large countdown only to restart it in
// the ordinary loop. Nested calls still consume their normal budget.
HAP_ENTRY Word hp_local_countdown(Word count, Word request_arity, Word, Space* space) {
    if (request_arity && (!space->may_forward || space->depth != arena.depth ||
                          !accepts_tail(space->self, request_arity == 2, true)))
        return 0;
    int64_t n;
    return number(count, n) && n >= 0 && uint64_t(n) <= space->calls_left ? yes : 0;
}

template <bool move>
static Word repeat(Word verb, Word a, Word b, Space* space, TailState* loop, Word batch) {
    if (!space->calls_left || !verb || verb != space->self || !b)
        return 0;
    --space->calls_left;
    if (loop->self != verb || loop->dyad != bool(a)) {
        if (!accepts_tail(verb, bool(a), false))
            return 0;
        loop->self = verb;
        loop->dyad = bool(a);
    }
    // A pure back edge only carries the arguments. The environment, self
    // and any enclosing request checkpoint predate the entry mark.
    const auto mark = loop->mark;
    Word status = yes;
    if (space->cursor > mark) {
        if (!space->in_suffix(a, mark) && !space->in_suffix(b, mark))
            space->cursor = mark;
        else if constexpr (move) {
            if (space->cursor - mark >= batch) {
                if (auto moved = compact_tail(*space, a, b, mark))
                    status = reinterpret_cast<Word>(moved);
            }
        }
    }
    if (poll_tasks)
        poll_tasks();
    return status;
}

HAP_ENTRY Word hp_local_repeat(Word verb, Word a, Word b, Space* space, TailState* loop) {
    return repeat<false>(verb, a, b, space, loop, 0);
}
HAP_ENTRY Word hp_local_carry(Word verb, Word a, Word b, Space* space, TailState* loop, Word batch) {
    return repeat<true>(verb, a, b, space, loop, batch);
}

// A request checks its argument from the root with a fresh budget.
// A nested form test must still count its own visits. Never reuse
// this fact for a child of a different descriptor.
static bool concrete_input(Space& space, Word x) {
    auto node = node_of(x);
    if (!node || !(node->auxiliary & RecoveryCost::marker))
        return is_form(x) == no;
    if (node->auxiliary & RecoveryCost::concrete)
        return true;
    if (is_form(x) != no)
        return false;
    if (space.in_suffix(x, 0))
        reinterpret_cast<Node*>(x - object_tag)->auxiliary |= RecoveryCost::concrete;
    return true;
}

HAP_ENTRY Word hp_local_recur(Word verb, Word a, Word b, Space* space, Word batch, Site sites) {
    const bool performed = batch != 0;
    if (performed && (!space->may_forward || space->depth != arena.depth ||
                      (a && !concrete_input(*space, a)) || !concrete_input(*space, b)))
        return 0;
    if (!space->calls_left || verb != space->self || !b)
        return 0;
    --space->calls_left;
    if (!accepts_tail(verb, bool(a), performed))
        return 0;
    Word status = yes;
    if (performed && space->saved && space->cursor - space->start >= batch) {
        status = next_batch(*space, a, b, sites);
        if (!status)
            return 0;
    }
    if (poll_tasks)
        poll_tasks();
    return status;
}

namespace {
// For a small family consisting solely of scalar constants, selection
// has no frame, constraints or pattern bindings. Ambiguity and an
// uncovered input must still be diagnosed by the regular selector.
const Rule* literal_match(const Callable& impl, Word x) {
    if (impl.literals)
        return indexed_literal(impl, x);
    if (impl.rules.size() > 32)
        return nullptr;
    const Rule* found = nullptr;
    const Rule* fallback = nullptr;
    for (const Rule& r : impl.rules) {
        if (r.dyad || r.rcell || r.rform)
            return nullptr;
        if (r.residual) {
            fallback = &r;
            continue;
        }
        const V& pattern = r.right;
        if (pattern.form || !pattern.scalar() || pattern.kind == Kind::any || pattern.kind > Kind::unit)
            return nullptr;
        auto hit = same(x, borrow(&pattern));
        if (!hit || (hit == yes && found))
            return nullptr;
        if (hit == yes)
            found = &r;
    }
    return found ? found : fallback;
}

bool accepts(Parameter check, Word x) {
    using Test = Parameter::Test;
    switch (check.test) {
    case Test::any:
        return true;
    case Test::form:
        return is_form(x) == yes;
    case Test::yes:
    case Test::no:
        return boolean(x) == truth_word(check.test == Test::yes);
    case Test::scalar:
        return check.kind == Kind::any ? primitive(x) != 0 : primitive(x) == form_word(check.kind);
    case Test::unsupported:
        return false;
    case Test::vector:
        break;
    }
    std::string_view bytes;
    if (check.kind == Kind::u8)
        return byte_span(x, bytes);
    if (check.kind == Kind::flag)
        return flags_span(x, bytes);
    if (check.kind == Kind::integer && object(x, Layout::integers))
        return true;
    if (check.kind == Kind::text && object(x, Layout::strings))
        return true;
    auto v = handle(x);
    return v && !v->form && v->shape.size() == 1 && !named(v->shape) && check.kind == v->kind;
}

// Binding has proved that every intermediate request simply passes
// the same operands on. Charge every skipped activation, including
// the dynamic limits observed by a nested native request.
class ForwardDepth {
    Space& space;
    unsigned skipped;

  public:
    ForwardDepth(Space& s, unsigned n) : space(s), skipped(n) {
        space.calls_left -= skipped;
        space.depth += skipped;
        arena.depth += skipped;
    }
    ForwardDepth(const ForwardDepth&) = delete;
    ForwardDepth& operator=(const ForwardDepth&) = delete;
    ~ForwardDepth() {
        arena.depth -= skipped;
        space.depth -= skipped;
    }
};

// A nested invocation is eligible only when no dispatch, lifting, result
// check or request can be skipped. Other equations resume in the caller.
Word nested(Word verb, Word a, Word b, Space* space, Site site) {
    const bool performed = site != nullptr;
    if (!space->calls_left || space->depth >= call_depth_limit || !b)
        return 0;
    --space->calls_left;
    if (auto target = bound_method(verb)) {
        if (target->effect != performed || target->dyad != bool(a) || (a && !accepts(target->left, a)) ||
            !accepts(target->right, b))
            return 0;
        if (performed) {
            if ((a && target->left.test != Parameter::Test::form && !concrete_input(*space, a)) ||
                (target->right.test != Parameter::Test::form && !concrete_input(*space, b)))
                return 0;
            if (const auto* path = target->chain; path && space->depth == arena.depth &&
                                                  path->skipped <= space->calls_left &&
                                                  path->skipped < call_depth_limit - space->depth) {
                ForwardDepth through(*space, path->skipped);
                auto& last = *path->destination;
                return selected(last.owner, last.body, last.env, a, b, *space, path->performed, last.request);
            }
            return selected(target->owner, target->body, target->env, a, b, *space, site, target->request);
        }
        return enter(*space, verb, target->body, target->env, a, b);
    }
    if (auto local = object(verb, Layout::closure)) {
        auto& rule = *static_cast<const LocalRule*>(local->data);
        if (performed || rule.dyad != bool(a))
            return 0;
        return enter(*space, verb, rule.body, rule.env, a, b);
    }
    auto fn = handle(verb);
    if (!fn || !fn->scalar() || fn->form || fn->kind != Kind::verb || !fn->payload)
        return 0;
    const auto* p = fn->payload->get_if<Closure>();
    if (!p || !*p)
        return 0;
    const auto& impl = **p;
    if (impl.prepare)
        return 0;
    if (impl.operation) {
        if (!performed || a || !impl.request)
            return 0;
        const auto port = impl.operation.target<Port>();
        if (!port || !concrete_input(*space, b))
            return 0;
        return at(site, [&] {
            check_effect(port->owner);
            return port->immediate(b, *space, site);
        });
    }
    if (!performed && !a)
        if (auto rows = object(b, Layout::byte_matrix))
            return mapped_rows(verb, *rows, *space);
    if (!performed && !a &&
        (object(b, Layout::bytes) || (handle(b) && handle(b)->kind == Kind::u8 && !handle(b)->scalar())))
        if (auto result = mapped_bytes(verb, b, *space))
            return result;
    const auto single = impl.rules.size() == 1;
    if (single && !performed && !a && impl.rules.front().index)
        return indexed_position(fn, b, *space);
    const Rule* chosen = single ? &impl.rules.front() : a ? nullptr : literal_match(impl, b);
    if (!chosen)
        return 0;
    const auto& r = *chosen;
    if (!r.value_method || r.dyad != bool(a) || r.effect != performed || r.index || r.kernel || r.counter ||
        r.returns.form || r.column_kernel || (r.words && (!r.rcell || (a && !r.lcell))))
        return 0;
    if (single && (r.residual || r.literal || (a && !accepts(parameter(r.left, r.lform, r.lcell), a)) ||
                   !accepts(parameter(r.right, r.rform, r.rcell), b)))
        return 0;
    if (performed &&
        ((a && !r.lform && !concrete_input(*space, a)) || (!r.rform && !concrete_input(*space, b))))
        return 0;
    if (performed)
        return selected(fn, r.value_method, captured(r), a, b, *space, site, r.request_entry);
    // The full key and all entry checks succeeded. The call budget
    // was charged at entry. A constant leaf has no child, capture,
    // request, scratch allocation or remaining check to execute.
    if (!single && impl.literals && (impl.literals->flags & LiteralIndex::results))
        return impl.literals->answer(static_cast<size_t>(chosen - impl.rules.data()));
    return enter(*space, verb, r.value_method, captured(r), a, b);
}
} // namespace
V port(Operation owned, Immediate immediate) {
    auto fn = std::make_shared<Callable>();
    fn->request = true;
    fn->operation = Port{write_scope, std::move(owned), std::move(immediate)};
    return stored(Kind::verb, std::move(fn));
}
HAP_ENTRY Word hp_local_call(Word verb, Word a, Word b, Space* space) {
    return nested(verb, a, b, space, nullptr);
}

HAP_ENTRY Word hp_local_dynamic(Word verb, Word a, Word b, Space* space, Site site) {
    auto answer = nested(verb, a, b, space, nullptr);
    return answer ? answer : complete(verb, a, b, *space, site);
}

// Expanded equations use the same call limit as direct calls.
// The emitter exposes their depth for the duration of a child call.
static bool enter_call(Space* space) {
    if (!space->calls_left || space->depth >= call_depth_limit)
        return false;
    --space->calls_left;
    return true;
}

// A lexical true-only, unit-valued equation can check the scalar
// without allocating a matcher. All other inputs use full dispatch.
HAP_ENTRY Word hp_local_assert(Word x, Word, Word, Space* space) {
    if (!enter_call(space))
        return 0;
    return boolean(x) == yes ? nothing : 0;
}

// A closed call is known lexically and cannot inspect its verb. Keep
// the same call budget and depth checks as an ordinary nested call.
// A direct child has already returned. A scratch-backed answer may
// still borrow storage from that child, so use the same release rules
// as a dynamic call. Only a declined pure call can request completion.
HAP_ENTRY Word hp_local_finish(Space* space, Word result, size_t mark, Word) {
    return space->finish(result, mark);
}
HAP_ENTRY void hp_local_rewind(size_t mark) noexcept {
    arena.values.rewind(mark);
}
HAP_ENTRY Word hp_local_complete(Word verb, Word a, Word b, Space* space, Site site) {
    return complete(verb, a, b, *space, site);
}

// The method address identifies the equation, not the environment.
// Two instances of a local verb can have different bindings.
static std::optional<Word> known_environment(Word verb, Method body, bool dyad) {
    if (auto target = bound_method(verb)) {
        if (target->effect || target->body != body || target->dyad != dyad ||
            target->left.test != Parameter::Test::any || target->right.test != Parameter::Test::any)
            return {};
        return target->env;
    }
    if (auto local = object(verb, Layout::closure)) {
        auto& rule = *static_cast<const LocalRule*>(local->data);
        if (rule.body != body || rule.dyad != dyad)
            return {};
        return rule.env;
    }
    auto fn = handle(verb);
    if (!fn || fn->kind != Kind::verb || !fn->scalar() || fn->form)
        return {};
    const auto& impl = *fn->get<Closure>();
    if (impl.rules.size() != 1 || impl.prepare)
        return {};
    const auto& rule = impl.rules.front();
    if (rule.value_method != body || rule.dyad != dyad || rule.effect)
        return {};
    return captured(rule);
}

static Word known(Word verb, Word a, Word b, Space* space, Method body) {
    if (!enter_call(space))
        return 0;
    if (auto env = known_environment(verb, body, bool(a)))
        return enter(*space, verb, body, *env, a, b);
    return 0;
}
HAP_ENTRY Word hp_local_inline_env(Word verb, Method body, Word dyad, Space* space) {
    if (!enter_call(space))
        return 0;
    return known_environment(verb, body, bool(dyad)).value_or(0);
}

HAP_ENTRY Word hp_local_known(Word verb, Word a, Word b, Space* space, Method body, Site site) {
    auto answer = known(verb, a, b, space, body);
    return answer ? answer : complete(verb, a, b, *space, site);
}
// Argument selection and depth checks have already succeeded. The
// compiled body cannot inspect the activation, save a checkpoint or
// restart. A pending Forward has not performed its request yet, so
// the ordinary entry still owns that dispatch and both source sites.
Word direct_request(P self, Method method, Word env, Word a, Word b, Space& caller, RequestEntry entry) {
    const auto mark = caller.cursor;
    try {
        auto result = enter(caller, borrow(self), method, env, a, b);
        if (result && !object(result, Layout::forward)) {
            // Terminal transfers return an already checked child reply.
            // Check the publication budget for a new calculation.
            unsigned visits = RecoveryCost::limit;
            if (entry == RequestEntry::transfer || recoverable(caller, result, visits))
                return result;
        }
    } catch (const std::invalid_argument&) {
        // Decline a pure primitive at its own source location.
    }
    caller.cursor = mark;
    return 0;
}

Word request(Word verb, Word a, Word b, Space& space, Site performed) {
    return nested(verb, a, b, &space, performed);
}
Word transition(P fn, Word state, Word input, Space& space, Site performed) {
    const auto& target = *fn->get<Closure>();
    if (target.operation || target.rules.size() != 1 || target.rules.front().effect)
        return request(borrow(fn), state, input, space, performed);

    // An ordinary pure dyad can finish in the caller's region. If it
    // returns a delayed request, let invoke_now decide how to perform
    // it. Nothing has committed on this path yet.
    Word result;
    try {
        result = nested(borrow(fn), state, input, &space, nullptr);
    } catch (const std::invalid_argument&) {
        // Match execute(): let the original primitive report its own
        // source site before the port can attribute it to the request.
        return 0;
    }
    if (!result)
        return 0;
    if (auto v = handle(result); v && v->kind == Kind::request)
        return 0;
    unsigned visits = RecoveryCost::limit;
    return recoverable(space, result, visits) ? result : 0;
}
HAP_ENTRY Word hp_local_forward(Word verb, Word a, Word b, Space* space, Site call, Site performed) {
    if (!space->may_forward || space->depth != arena.depth || !handle(verb) || !b)
        return 0;
    if (auto result = request(verb, a, b, *space, performed))
        return result;
    return forward(*space, handle(verb), a, b, call, performed);
}
} // namespace hap::rt::transient

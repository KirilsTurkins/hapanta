#include "core/cells.hpp"
#include "device/placement.hpp"
#include "common/integer_slot.hpp"
#include "common/map_guard.hpp"
#include "core/slice.hpp"
#include "core/debug.hpp"
#include "core/immediate.hpp"
#include "core/immediate_call.hpp"
#include "core/edit.hpp"
#include "core/fixed.hpp"
#include "core/poll.hpp"
#include "values/entry.hpp"
#include "values/space.hpp"
#include "core/restart.hpp"
#include "core/words.hpp"
#include "array/repeat.hpp"
#include "array/columns.hpp"
#include "array/lookup.hpp"

#include <algorithm>

#include <optional>
#include <bit>
#include <unordered_map>
#include <utility>

namespace hap::rt {
// Keys borrow immutable scalar text owned by the rules. Rule-vector
// reallocation moves the handles, leaving the string storage intact.
struct TextCases {
    std::unordered_map<std::string_view, size_t> lookup;
    size_t fallback = unknown;
    bool literals = false;
    bool add(const Rule& r, size_t i) {
        if (r.dyad || r.rcell)
            return false;
        if (r.residual) {
            fallback = i;
            return true;
        }
        if (r.right.kind != Kind::text || !r.right.scalar() || r.right.form)
            return false;
        literals |= r.literal;
        auto [it, unique] = lookup.emplace(r.right.get<Strings>()[0], i);
        if (!unique)
            it->second = unknown;
        return true;
    }
    const Rule* select(const Callable& fn, const V& x) const {
        if (x.kind == Kind::text && x.scalar() && !x.form) {
            const auto it = lookup.find(x.get<Strings>()[0]);
            if (it != lookup.end()) {
                if (it->second == unknown)
                    throw std::invalid_argument("overlapping equations");
                return &fn.rules[it->second];
            }
        }
        return fallback == unknown ? nullptr : &fn.rules[fallback];
    }
};

namespace {
bool same_axes(P x, const V& pattern) {
    if (!pattern.form || x->shape.size() != pattern.shape.size())
        return false;
    for (size_t i = 0; i < x->shape.size(); ++i)
        if (x->shape[i].name != pattern.shape[i].name)
            return false;
    return true;
}
void append_rule(Callable& fn, const Rule& rule) {
    constexpr size_t threshold = 8;
    fn.literals = nullptr;
    fn.rules.push_back(rule);
    if (fn.rules.size() == threshold) {
        auto table = std::make_shared<TextCases>();
        table->lookup.reserve(threshold);
        for (size_t i = 0; i < threshold; ++i)
            if (!table->add(fn.rules[i], i))
                return;
        fn.cases = std::move(table);
    } else if (fn.cases) {
        if (fn.cases.use_count() > 1)
            fn.cases = std::make_shared<TextCases>(*fn.cases);
        if (!fn.cases->add(fn.rules.back(), fn.rules.size() - 1))
            fn.cases.reset();
    }
}
struct Restart {
    P left = nullptr, right = nullptr;
    Site call = nullptr, perform = nullptr;
};
struct Active;
thread_local Active* current = nullptr;
struct Active {
    P self;
    Active* outer = current;
    Restart next;
    bool resumed = false;
    V* local_left = nullptr;
    V* local_right = nullptr;
    std::shared_ptr<GrowingIndex> index;
    explicit Active(P fn) : self(fn) {
        current = this;
    }
    ~Active() {
        current = outer;
    }
};
struct Depth {

    Depth() {
        if (arena.depth >= call_depth_limit)
            throw std::runtime_error("native call depth exceeds 192");
        ++arena.depth;
    }
    ~Depth() {
        --arena.depth;
    }
};
bool matches(const V& pattern, const V& value, Constraints& seen) {
    if (pattern.kind == Kind::any && !pattern.form)
        return true;
    if (pattern.kind == Kind::record && !pattern.form) {
        if (value.kind != Kind::record || !value.scalar())
            return false;
        const auto& expected = pattern.get<Fields>();
        const auto& actual = value.get<Fields>();
        if (expected.size() != actual.size())
            return false;
        for (const auto& [key, v] : expected) {
            auto it = actual.find(key);
            if (it == actual.end() || !matches(v, it->second, seen))
                return false;
        }
        return true;
    }
    return conforms(value, pattern, seen);
}
bool form_query(P a, P b, const Rule* rule) {
    return (a && a->form && !(rule && rule->lform)) || (b->form && !(rule && rule->rform));
}
V delayed(Operation operation, P a, P b, const Rule* rule = nullptr) {
    if (form_query(a, b, rule))
        throw std::invalid_argument("a form query cannot perform a request");
    auto task = std::make_shared<Callable>();
    task->operation = [operation = std::move(operation), left = a ? std::optional{*a} : std::nullopt,
                       right = *b](P, P, Site site) {
        return operation(left ? &*left : nullptr, &right, site);
    };
    return stored(Kind::request, std::move(task));
}
V checked_result(const Rule& rule, P a, P b, V value) {
    if (!rule.returns.form)
        return value;
    Constraints vars;
    if (rule.lcell && !conforms(*a, rule.left, vars))
        throw std::logic_error("unexpected left cell");
    if (rule.rcell && !conforms(*b, rule.right, vars))
        throw std::logic_error("unexpected right cell");
    if (rule.effect && value.form)
        fault(rule.declaration, "result violates law, a request reply must be concrete");
    bool valid = false;
    try {
        valid = conforms(value, rule.returns, vars);
    } catch (const std::invalid_argument&) {
        // A length disagreement is a failed result contract too.
    }
    if (!valid)
        fault(rule.declaration,
              "result violates law, expected " + type_name(rule.returns) + ", got " + type_name(value));
    return value;
}
// A descriptor parameter distinguishes a form from a concrete value.
// It imposes no extra shape constraint on a wildcard pattern.
bool descriptor_arguments(const Rule& rule, P a, P b) {
    return (!rule.lform || (a && a->form)) && (!rule.rform || (b && b->form));
}
const Rule* select_rule(const Callable& impl, P a, P b) {
    if (!a && impl.literals)
        if (auto rule = transient::indexed_literal(impl, reinterpret_cast<transient::Word>(b)))
            return rule;
    const Rule* chosen = nullptr;
    const Rule* residual = nullptr;
    std::string mismatch;
    if (impl.cases) {
        if (!a)
            chosen = impl.cases->select(impl, *b);
    } else
        for (const auto& rule : impl.rules) {
            if (rule.dyad != bool(a))
                continue;
            if (!descriptor_arguments(rule, a, b)) {
                mismatch = "expected a form argument";
                continue;
            }
            if (rule.residual) {
                residual = &rule;
                continue;
            }
            Constraints seen;
            auto accepts = [&](const V& pattern, bool consume, P x) {
                if (!x)
                    return true;
                if (!consume)
                    return matches(pattern, *x, seen);
                if (pattern.kind <= Kind::unit && same_axes(x, pattern))
                    return conforms(*x, pattern, seen);
                if (!rule.effect && pattern.form && pattern.scalar() && pattern.kind <= Kind::unit)
                    return pattern.kind == Kind::any || pattern.kind == x->kind;
                const auto part = Partition(x, pattern);
                if (rule.effect && !part.frame.empty())
                    throw std::invalid_argument("requests cannot lift over a frame");
                return conforms(part.prototype(), pattern, seen);
            };
            bool applicable = false;
            try {
                applicable = accepts(rule.left, rule.lcell, a) && accepts(rule.right, rule.rcell, b);
            } catch (const std::invalid_argument& error) {
                // Fixed lengths and repeated extents participate in selection.
                // A mismatch in one candidate must not hide a matching sibling.
                if (mismatch.empty())
                    mismatch = error.what();
            }
            if (applicable) {
                if (chosen)
                    throw std::invalid_argument("overlapping equations");
                chosen = &rule;
            }
        }
    if (!chosen)
        chosen = residual;
    if (!chosen && !mismatch.empty())
        throw std::invalid_argument(mismatch);
    if (!chosen)
        throw std::invalid_argument("no matching equation for " + (a ? type_name(*a) + " and " : "") +
                                    type_name(*b));
    return chosen;
}

P ordinary_body(const Rule& rule, P a, P b, Site site) {
    DebugFrame source(&rule.env);
    return rule.body(environment(&rule.env), a, b, site);
}

P run_body(const Rule& rule, P a, P b, Site site) {
    if (rule.value_method && !debug_attached)
        if (auto answer = transient::attempt(rule.value_method, current ? current->self : nullptr,
                                             transient::captured(rule), a, b, rule.effect)) {
            if (!*answer && current)
                current->resumed = true;
            return *answer;
        }
    return ordinary_body(rule, a, b, site);
}

// A restart carries pointers only until the current body returns. Own
// both arguments before dropping the old arena or overwriting either
// parameter. This covers swaps and closures capturing the previous state.
V restart(Active& active, const Scope& frame) {
    V left, right;
    active.local_left = &left;
    active.local_right = &right;
    const auto& self = *active.self;
    const auto& impl = *self.get<Closure>();
    for (;;) {
        auto next = active.next;
        active.next = {};
        const bool dyad = next.left != nullptr;
        V l = dyad ? *next.left : V{}, r = *next.right;
        left = std::move(l);
        right = std::move(r);
        arena.values.rewind(frame.mark);
        arena.current_index = frame.saved_index;
        if (poll_tasks)
            poll_tasks();
        P a = dyad ? &left : nullptr, b = &right;
        const auto& rule = *at(next.call, [&] { return select_rule(impl, a, b); });
        // A tail can choose a sibling equation. Retain the normal
        // dispatcher if it needs lifting, a result law or a different
        // effect. Only performed requests may enter an effect body.
        if (rule.effect != bool(next.perform) || rule.returns.form || rule.kernel ||
            (rule.lcell && !same_axes(a, rule.left)) || (rule.rcell && !same_axes(b, rule.right))) {
            auto answer = at(next.call, [&] { return invoke(self, a, b, next.call); });
            if (next.perform)
                return at(next.perform, [&] { return perform(answer, next.perform); });
            return answer;
        }
        if (rule.effect && form_query(a, b, &rule))
            fault(next.call, "a form query cannot perform a request");
        auto site = next.perform ? next.perform : next.call;
        // A pure decline must stay on the ordinary loop to avoid
        // speculating over the same tail repeatedly. A resumed suffix
        // has already performed at least one request. Its next iteration
        // can start with a fresh region without replaying that request.
        const bool resume = std::exchange(active.resumed, false) && rule.effect;
        auto answer =
            at(site, [&] { return resume ? run_body(rule, a, b, site) : ordinary_body(rule, a, b, site); });
        if (answer)
            return frame.take(answer);
        if (!active.next.right)
            throw std::logic_error("missing recursive result");
    }
}

V call_rule(const Rule& rule, P self, P a, P b, Site site) {
    Scope scope;
    Active active(self);
    if (rule.counter && a && !a->form && !b->form && self->get<Closure>()->rules.size() == 1) {
        auto result = countdown(rule, *a, *b, site);
        if (result.payload)
            return result;
    }
    if (rule.kernel && rule.family == Family::matrix)
        return checked_result(rule, a, b, contract(*a, *b, site, std::bit_cast<Matrix>(rule.kernel)));
    if (rule.kernel && rule.family != Family::map && (!a || a->shape == b->shape))
        return checked_result(rule, a, b, run_kernel(rule, a, b, b->shape, site));
    const auto result = run_body(rule, a, b, site);
    if (!result && active.next.right)
        return restart(active, scope);
    if (!result)
        throw std::logic_error("missing native result");
    return checked_result(rule, a, b, scope.take(result));
}

// A leading guard may need a full scalar algorithm. The vector entry
// leaves markers in the private result, never in the input. Finish in
// source order so the first fault has its original cell and call site.
// A genuine NaN with the same bits is simply evaluated again.
template <class T, class Bits>
void replay_cells(V& output, const Rule& rule, P self, P a, P b, Site site, Bits marker) {
    auto data = elements<T>(output);
    for (size_t i = 0; i < data.size(); ++i) {
        if (std::bit_cast<Bits>(data[i]) != marker)
            continue;
        if (b->scalar()) {
            output = call_rule(rule, self, a, b, site);
            return;
        }
        Scope scope;
        if (arena.current_index == unknown)
            arena.current_index = i;
        auto left = a ? slice_item(*a, i) : V{};
        auto right = slice_item(*b, i);
        auto answer = call_rule(rule, self, a ? &left : nullptr, &right, site);
        assign(output, i, answer);
    }
}
} // namespace
namespace {
// Extract the trip count only after normal pattern selection. A second
// equation, a constrained state, or an unbounded count can require
// another dispatch on the next iteration.
const Rule* counted_rule(P a, P b, Native original, uint64_t& remaining) {
    if (!current || !current->self || !b || b->form || b->kind != Kind::integer || !b->scalar())
        return nullptr;
    auto& impl = *current->self->get<Closure>();
    if (impl.rules.size() != 1)
        return nullptr;
    const auto& rule = impl.rules.front();
    if (rule.body != original || rule.returns.form || rule.kernel || rule.residual || rule.lform ||
        rule.rform || rule.lcell || (a && (rule.left.form || rule.left.kind != Kind::any)) ||
        (rule.rcell ? rule.right.kind != Kind::integer || !rule.right.scalar()
                    : rule.right.form || rule.right.kind != Kind::any))
        return nullptr;
    if (!b->get<Numbers>().front().n.fits_unsigned(remaining) || !remaining)
        return nullptr;
    return &rule;
}

template <bool Indexed> P counted(P env, P a, P b, Site site, Native step, Native original) {
    uint64_t remaining;
    auto selected = counted_rule(a, b, original, remaining);
    if (!selected)
        return nullptr;
    auto& impl = *current->self->get<Closure>();
    const auto& rule = *selected;
    return result(site, [&]() -> V {
        Active iteration(current->self);
        V state = a ? *a : V{}, index;
        iteration.local_left = &state;
        P left = a ? &state : nullptr;
        Site end = site;
        while (remaining) {
            if constexpr (Indexed) {
                // A captured index must keep its old value. Otherwise the
                // exact scalar can be refreshed in its existing storage.
                if (index.writable())
                    index.write<Numbers>().front().n = Integer::natural(remaining);
                else
                    index = natural(remaining);
            }
            {
                Scope scratch;
                auto right = Indexed ? &index : b;
                auto answer = step(env, left, right, end);
                if (answer)
                    return scratch.take(answer);
                auto next = std::exchange(iteration.next, Restart{});
                if (next.right != right || rule.effect != bool(next.perform))
                    throw std::logic_error("inconsistent counted iteration");
                if (bool(next.left) != rule.dyad) {
                    auto n = natural(remaining - 1);
                    at(next.call, [&] { return select_rule(impl, next.left, &n); });
                    throw std::logic_error("counted iteration changed valence");
                }
                end = next.perform ? next.perform : next.call;
                if (left) {
                    if (rule.effect && next.left->form)
                        fault(next.call, "a form query cannot perform a request");
                    // The new state can be a member of its predecessor.
                    V keep_next = *next.left;
                    state = std::move(keep_next);
                }
            }
            --remaining;
            if (poll_tasks)
                poll_tasks();
        }
        // Re-enter at zero for the original base case, with all original
        // source locations. No per-step frame survives this call.
        Scope scratch;
        auto zero = integer(0);
        auto answer = original(env, left, &zero, end);
        if (!answer)
            throw std::logic_error("missing countdown base case");
        return scratch.take(answer);
    });
}
} // namespace
// An optimistic bulk edit has no externally visible stores. Failure
// falls through to the indexed implementation, which can retain and
// mutate its private restart argument, including for a failing prefix.
namespace {
P attempt_edit(P env, P a, P b, Site site, Site name, ByteKernel update, Native original) {
    if (!a || a->form || a->shape.size() != 1 || named(a->shape) || arena.depth >= call_depth_limit)
        return nullptr;
    uint64_t n;
    auto rule = counted_rule(a, b, original, n);
    if (!rule || !rule->dyad || rule->effect || n > a->size())
        return nullptr;
    return at(site, [&]() -> P {
        Map numeric = nullptr;
        if (name) {
            if (!env || env->kind != Kind::record || !env->scalar() || env->form)
                return nullptr;
            auto& captures = env->get<Fields>();
            auto action = captures.find(std::string_view(name));
            if (action == captures.end())
                return nullptr;
            auto scalar = edits::scalar_rule(action->second, a->kind);
            if (!scalar)
                return nullptr;
            update = scalar->bytes.kernel;
            numeric = scalar->kernel;
        }
        auto result = edits::prefix(*a, n, update, numeric);
        return result.payload ? keep(std::move(result)) : nullptr;
    });
}
} // namespace
HAP_ENTRY P hp_edit_cycle(P env, P a, P b, Site site, ByteKernel update, Native original) {
    return attempt_edit(env, a, b, site, nullptr, update, original);
}
HAP_ENTRY P hp_edit_member(P env, P a, P b, Site site, Site name, Native original) {
    return attempt_edit(env, a, b, site, name, nullptr, original);
}
HAP_ENTRY P hp_cycle(P env, P left, P right, Site site, Native step, Native body) {
    return counted<false>(env, left, right, site, step, body);
}
HAP_ENTRY P hp_indexed_cycle(P env, P left, P right, Site site, Native step, Native body) {
    return counted<true>(env, left, right, site, step, body);
}
V* restart_argument(P input) noexcept {
    if (!current)
        return nullptr;
    if (input == current->local_left)
        return current->local_left;
    if (input == current->local_right)
        return current->local_right;
    return nullptr;
}
std::shared_ptr<GrowingIndex>* restart_index(P input) noexcept {
    return current && input && current->local_left == input ? &current->index : nullptr;
}
V callable(Operation f, bool request) {
    auto fn = std::make_shared<Callable>();
    if (request) {
        fn->operation = [owner = write_scope, op = std::move(f)](P a, P b, Site site) {
            check_effect(owner);
            return op(a, b, site);
        };
    } else
        fn->operation = std::move(f);
    fn->request = request;
    return stored(Kind::verb, std::move(fn));
}
V perform(const V& task, Site site) {
    if (!task.scalar() || task.kind != Kind::request || task.form)
        throw std::invalid_argument("⎕ requires one request");
    return task.get<Closure>()->operation(nullptr, nullptr, site);
}
namespace {
V invoke_cpu(const Rule* chosen, const V& fn, P a, P b, Site site) {
    if (chosen->index)
        return indexed_lookup(*chosen->index, *b);
    if (!chosen->lcell && !chosen->rcell)
        return call_rule(*chosen, &fn, a, b, site);
    // A concrete scalar law describes each successful cell. A query
    // needs no invented truth value for a guard and an empty frame has
    // no calls. Still resolve overloads and agree both frames first.
    const auto& contract = chosen->returns;
    if (contract.form && contract.scalar() && contract.kind >= Kind::integer &&
        contract.kind <= Kind::character && chosen->rcell && chosen->right.scalar() && !chosen->rform &&
        (!a || (chosen->lcell && chosen->left.scalar() && !chosen->lform)) &&
        (b->form || (a && a->form) || !b->size() || (a && !a->size()))) {
        auto frame = a ? agree(a->shape, b->shape) : b->shape;
        if (b->form || (a && a->form))
            return form(contract.kind, std::move(frame));
        if (!volume(frame))
            return allocate(contract, frame);
    }
    if (!chosen->columns.empty() || chosen->column_kernel) {
        auto out = apply_columns(*chosen, a, b, site);
        if (out.payload)
            return out;
    }
    if (chosen->bytes.kernel && !a && chosen->bytes.accepts(*b)) {
        auto output = chosen->bytes.run(*b);
        if (output.payload)
            return output;
        // An invalid packed digit must fail at the original ⊥ site and cell.
    }
    if (chosen->words) {
        size_t failure = unknown;
        auto output = map_words(*chosen->words, a, b, failure);
        if (output.payload)
            return output;
        if (failure != unknown) {
            Scope scope;
            if (arena.current_index == unknown && ((a && !a->scalar()) || !b->scalar()))
                arena.current_index = failure;
            auto left = a && !a->scalar() ? cell(*a, failure) : V{};
            auto right = !b->scalar() ? cell(*b, failure) : V{};
            call_rule(*chosen, &fn, left.payload ? &left : a, right.payload ? &right : b, site);
            throw std::logic_error("word map fault did not reproduce");
        }
    }
    if (chosen->kernel && chosen->family == Family::map && (!a || a->shape == b->shape) &&
        (!chosen->guarded || (!form_query(a, b, chosen) && b->size() != 0)) &&
        (!chosen->replay_first || (!debug_attached && chosen->returns.form && chosen->returns.scalar() &&
                                   chosen->returns.kind == b->kind))) {
        auto value = run_kernel(*chosen, a, b, b->shape, site);
        if (chosen->replay_first) {
            if (value.kind == Kind::f32)
                replay_cells<float>(value, *chosen, &fn, a, b, site, guard::single);
            else
                replay_cells<double>(value, *chosen, &fn, a, b, site, guard::wide);
        }
        if (chosen->returns.form && (!chosen->returns.shape.empty() || (chosen->returns.kind != Kind::any &&
                                                                        chosen->returns.kind != value.kind)))
            fault(chosen->declaration, "result violates scalar map law");
        return value;
    }
    if ((!chosen->lcell || same_axes(a, chosen->left)) && (!chosen->rcell || same_axes(b, chosen->right)) &&
        !(chosen->returns.kind == Kind::alternative && form_query(a, b, chosen)))
        return call_rule(*chosen, &fn, a, b, site);
    auto l = Partition(a, chosen->lcell ? chosen->left : V{});
    auto r = Partition(b, chosen->rcell ? chosen->right : V{});
    l.descriptor = chosen->lform;
    r.descriptor = chosen->rform;
    return lift(
        l, r, [&](P x, P y, Site s) { return call_rule(*chosen, &fn, x, y, s); }, site, &chosen->returns);
}

// Keep timing state off the hot, unmarked invocation path. Select the
// equation only once, and time exactly the implementation that ran.
V invoke_device(const Rule* chosen, const V& fn, P a, P b, Site site, bool lifted) {
    device::Trial trial;
    auto result = device_map(*chosen, a, b, trial);
    if (result.payload) {
        if (!lifted)
            result = checked_result(*chosen, a, b, std::move(result));
        trial.finish();
        return result;
    }
    auto host = invoke_cpu(chosen, fn, a, b, site);
    if (trial.measuring_cpu())
        trial.finish();
    return host;
}
} // namespace
V invoke(const V& fn, P a, P b, Site site) {
    Depth depth;
    if (fn.kind == Kind::view && !a)
        return apply_view(fn, *b);
    if (!fn.scalar() || fn.kind != Kind::verb || fn.form)
        throw std::invalid_argument("expected a verb");
    const auto& impl = *fn.get<Closure>();
    if (impl.operation) {
        if (impl.request)
            return delayed(impl.operation, a, b);
        return impl.operation(a, b, site);
    }
    auto chosen = select_rule(impl, a, b);
    if (chosen->effect) {
        // The retained verb owns the immutable rule vector. Holding
        // its handle also prevents in-place overload extension.
        const auto index = static_cast<size_t>(chosen - impl.rules.data());
        return delayed(
            [index, self = fn](P x, P y, Site s) {
                Depth active;
                return call_rule(self.get<Closure>()->rules.at(index), &self, x, y, s);
            },
            a, b, chosen);
    }
    // A validated map preserves each cell. Keep ordinary partitioning
    // for permutations and different cell ranks. Select the rule first
    // so overloads, repeated extents and contracts still apply.
    if (chosen->device && !debug_attached && !b->form && (!a || !a->form)) {
        const auto dense = [](P input, const V& pattern) {
            return pattern.scalar() || same_axes(input, pattern) ||
                   (!named(pattern.shape) && !named(input->shape));
        };
        bool suitable = !chosen->rcell || dense(b, chosen->right);
        if (a)
            suitable =
                suitable && chosen->lcell == chosen->rcell &&
                (!chosen->lcell || (chosen->left.shape == chosen->right.shape && dense(a, chosen->left)));
        const bool lifted = (chosen->rcell && !same_axes(b, chosen->right)) ||
                            (a && chosen->lcell && !same_axes(a, chosen->left));
        const auto& contract = chosen->returns;
        if (suitable && (!lifted || !contract.form ||
                         (contract.kind == chosen->right.kind && contract.shape == chosen->right.shape))) {
            return invoke_device(chosen, fn, a, b, site, lifted);
        }
    }
    return invoke_cpu(chosen, fn, a, b, site);
}

// The verifier requires an immediate return. The arguments remain
// live until restart has retained both handles.
HAP_ENTRY P hp_recur(P fn, P a, P b, Site call, Site performed) {
    if (!current || !current->self || current->self->payload != fn->payload || !b)
        fault(call, "invalid tail call");
    current->next = {a, b, call, performed};
    return nullptr;
}
HAP_ENTRY P hp_self(P, P, P, Site site) {
    if (!current)
        fault(site, "self reference outside an equation");
    return current->self;
}
HAP_ENTRY P hp_any(P, P, P, Site) {
    return keep(V{});
}
HAP_ENTRY P hp_function(Native body, P env, P signature, Site site) {
    auto f = std::make_shared<Callable>();
    auto& r = f->rules.emplace_back();
    r.body = body;
    if (env)
        r.env = *env;
    if (signature) {
        auto has_key = [&](const char* key) { return has(*signature, key); };
        r.dyad = has_key("left");
        r.lcell = has_key("lcell");
        r.rcell = has_key("rcell");
        r.lform = has_key("lform");
        r.rform = has_key("rform");
        r.effect = has_key("effect");
        r.residual = has_key("residual");
        if (r.dyad)
            r.left = field(*signature, "left");
        if (has_key("right"))
            r.right = field(*signature, "right");
        if (has_key("returns"))
            r.returns = field(*signature, "returns");
    }
    r.declaration = site;
    return keep(stored(Kind::verb, std::move(f)));
}
namespace {
P rule(Native body, P env, P a, P b, bool lcell, bool rcell, Site site, bool literal = false,
       ScalarMethod method = nullptr) {
    auto f = std::make_shared<Callable>();
    auto& r = f->rules.emplace_back();
    r.body = body;
    if (env)
        r.env = *env;
    if (a)
        r.left = *a;
    r.right = *b;
    r.dyad = a != nullptr;
    r.literal = literal;
    // Only a bare declaration can supply a scalar method. Establish
    // this while constructing the rule. A later overload invalidates
    // the single-rule condition without mutating earlier closures.
    if (method && body && !literal && !lcell && !rcell && b->kind == Kind::any && !b->form &&
        (!a || (a->kind == Kind::any && !a->form)))
        r.scalar_method = method;
    r.lcell = lcell;
    r.rcell = rcell;
    r.declaration = site;
    Site columns = nullptr;
    if (!a && r.scalar_method && ScalarEntry(uint8_t(method[sizeof(int32_t)])) == ScalarEntry::columns)
        columns = method + sizeof(int32_t) + sizeof(ScalarEntry);
    return keep(stored(Kind::verb, Closure{std::move(f), columns}));
}
} // namespace
HAP_ENTRY P hp_rule_literal(Native body, P env, P b, Site s) {
    return rule(body, env, nullptr, b, false, false, s, true);
}
HAP_ENTRY P hp_rule_p(Native body, P env, P b, Site s) {
    return rule(body, env, nullptr, b, false, false, s);
}
// A method belongs to one immutable equation. Only the original dispatch
// selects it. A derived callable or overload never changes which body ran.
namespace {
P attach_method(P value, transient::Method method, const char* request = nullptr) {
    auto& equation = value->get<Closure>()->rules.front();
    equation.value_method = method;
    Site destination = nullptr;
    if (equation.effect && request) {
        using namespace transient;
        equation.request_entry = static_cast<RequestEntry>(request[RequestPlan::kind]);
        if (equation.request_entry == RequestEntry::transfer &&
            request[RequestPlan::arity] == (equation.dyad ? 2 : 1))
            destination = request + RequestPlan::site;
    }
    transient::bind(equation, destination);
    return value;
}
} // namespace
HAP_ENTRY P hp_value_function(Native body, P env, P signature, Site s, transient::Method method) {
    return attach_method(hp_function(body, env, signature, s), method);
}
HAP_ENTRY P hp_value_request(Native body, P env, P signature, Site s, transient::Method method,
                             const char* request) {
    return attach_method(hp_function(body, env, signature, s), method, request);
}
HAP_ENTRY P hp_value_rule_literal(Native body, P env, P b, Site s, transient::Method method) {
    return attach_method(rule(body, env, nullptr, b, false, false, s, true), method);
}
HAP_ENTRY P hp_value_rule_p(Native body, P env, P b, Site s, transient::Method method) {
    return attach_method(rule(body, env, nullptr, b, false, false, s), method);
}
HAP_ENTRY P hp_value_rule_c(Native body, P env, P b, Site s, transient::Method method) {
    return attach_method(rule(body, env, nullptr, b, false, true, s), method);
}
HAP_ENTRY P hp_scalar_rule_p(Native body, P env, P b, Site s, ScalarMethod method) {
    return rule(body, env, nullptr, b, false, false, s, false, method);
}
HAP_ENTRY P hp_scalar_rule_pp(Native body, P env, P b, Site s, P a, ScalarMethod method) {
    return rule(body, env, a, b, false, false, s, false, method);
}
HAP_ENTRY P hp_rule_c(Native body, P env, P b, Site s) {
    return rule(body, env, nullptr, b, false, true, s);
}
#define DYAD(kind, l, r)                                                                                     \
    HAP_ENTRY P hp_value_rule_##kind(Native body, P env, P b, Site s, P a, transient::Method method) {       \
        return attach_method(rule(body, env, a, b, l, r, s), method);                                        \
    }                                                                                                        \
    HAP_ENTRY P hp_rule_##kind(Native body, P env, P b, Site s, P a) {                                       \
        return rule(body, env, a, b, l, r, s);                                                               \
    }
DYAD(pp, false, false)
DYAD(pc, false, true)
DYAD(cp, true, false)
DYAD(cc, true, true)
#undef DYAD

HAP_ENTRY P hp_guarded_map(P fn, Map kernel, uint64_t replay, Site) {
    auto f = std::make_shared<Callable>(*fn->get<Closure>());
    auto& r = f->rules.at(0);
    r.kernel = kernel;
    r.guarded = true;
    r.replay_first = replay != 0;
    return keep(stored(Kind::verb, std::move(f)));
}
HAP_ENTRY P hp_specialize(P fn, Map kernel, P locations, Site) {
    auto f = std::make_shared<Callable>(*fn->get<Closure>());
    auto& r = f->rules.at(0);
    r.kernel = kernel;
    if (locations)
        for (auto& s : locations->get<Cells>())
            r.sites.push_back(string(s));
    return keep(stored(Kind::verb, std::move(f)));
}
namespace {
P specialized(P fn, Map kernel, Family family, unsigned width = 0) {
    auto f = std::make_shared<Callable>(*fn->get<Closure>());
    auto& r = f->rules.at(0);
    r.kernel = kernel;
    r.family = family;
    r.width = width;
    return keep(stored(Kind::verb, std::move(f)));
}
} // namespace
HAP_ENTRY P hp_byte_kernel(P fn, ByteKernel k, uint64_t dimensions, Site) {
    auto f = std::make_shared<Callable>(*fn->get<Closure>());
    f->rules.at(0).bytes = {k, dimensions};
    return keep(stored(Kind::verb, std::move(f)));
}
HAP_ENTRY P hp_matrix_kernel(P fn, Map k, P, Site) {
    return specialized(fn, k, Family::matrix);
}
HAP_ENTRY P hp_tree_kernel(P fn, Map k, P, Site) {
    return specialized(fn, k, Family::tree);
}
HAP_ENTRY P hp_sum_kernel(P fn, Map k, P, Site) {
    return specialized(fn, k, Family::sum);
}
HAP_ENTRY P hp_window_kernel(P fn, Map k, unsigned width, Site) {
    return specialized(fn, k, Family::window, width);
}
HAP_ENTRY P hp_overload(P first, P next, P, Site) {
    auto f = std::make_shared<Callable>(*first->get<Closure>());
    f->literals = nullptr;
    f->cases.reset();
    f->rules.push_back(next->get<Closure>()->rules.at(0));
    return keep(stored(Kind::verb, std::move(f)));
}
HAP_ENTRY P hp_extend(P first, P next, P, Site) {
    const auto& base = first->get<Closure>();
    const auto& extra = next->get<Closure>()->rules.at(0);
    // Last use of the builder in SSA does not rule out an older closure,
    // a record or another handle retaining the previous equation set.
    if (!base.columns && first->payload.use_count() == 1 && base.target.use_count() == 1 && first != next) {
        append_rule(*base, extra);
        return first;
    }
    auto f = std::make_shared<Callable>(*base);
    append_rule(*f, extra);
    return keep(stored(Kind::verb, std::move(f)));
}
namespace {
// A sole, unconstrained equation receives its arguments verbatim. It
// cannot lift, defer an effect, or select a different rule on entry.
const Rule* sole_rule(P fn, P a) {
    if (fn->kind != Kind::verb || !fn->scalar() || fn->form || !fn->payload)
        return nullptr;
    auto owner = fn->payload->get_if<Closure>();
    if (!owner || !*owner)
        return nullptr;
    const auto& impl = **owner;
    if (impl.operation || impl.rules.size() != 1 || impl.cases)
        return nullptr;
    auto& r = impl.rules.front();
    if (r.dyad != bool(a) || r.index || r.kernel || r.counter || r.device)
        return nullptr;
    return &r;
}
const Rule* plain_equation(P fn, P a, P b) {
    auto selected = sole_rule(fn, a);
    if (!selected || selected->scalar_method)
        return selected;
    auto& r = *selected;
    if (r.effect || r.residual || r.literal || r.lcell || r.rcell || r.returns.form || !r.body ||
        !descriptor_arguments(r, a, b))
        return nullptr;
    if (r.right.kind != Kind::any || r.right.form || (a && (r.left.kind != Kind::any || r.left.form)))
        return nullptr;
    return &r;
}
P direct_call(const Rule& rule, P fn, P a, P b, Site site, bool attempt = true) {
    Depth depth;
    Scope scope;
    Active active(fn);
    auto answer = attempt ? run_body(rule, a, b, site) : ordinary_body(rule, a, b, site);
    if (answer && arena.values.size() == scope.mark + 1 && answer == &arena.values.back()) {
        // Transfer ownership of the one fresh handle to the caller.
        ++scope.mark;
        return answer;
    }
    V value;
    if (answer)
        value = scope.take(answer);
    else if (active.next.right)
        value = restart(active, scope);
    else
        throw std::logic_error("missing native result");
    arena.values.rewind(scope.mark);
    auto out = keep(std::move(value));
    ++scope.mark;
    return out;
}
IntegerSlot call_value(P fn, P a, P b, Site site) {
    if (auto rule = plain_equation(fn, a, b)) {
        // Only a closed, effect-free scalar observation can supply an
        // immediate value. Declines and debugging enter the ordinary rule.
        IntegerSlot value;
        if (rule->scalar_method && !debug_attached && arena.depth + 65 < call_depth_limit &&
            run_scalar(rule->scalar_method, a, b, value))
            return value;
        return {direct_call(*rule, fn, a, b, site), 0};
    }
    return {keep(invoke(*fn, a, b, site)), 0};
}
} // namespace
// A failed compact child can finish at its own ordinary entry. Preserve
// the enclosing depth and source site, and skip a second speculation on
// the same body. No effectful or lifted equation is eligible here.
P transient::ordinary(P fn, P a, P b, Site site, unsigned depth) {
    auto rule = plain_equation(fn, a, b);
    if (!rule || !rule->body || rule->scalar_method || fn->get<Closure>()->prepare)
        return nullptr;
    struct Restore {
        size_t saved = arena.depth;
        ~Restore() {
            arena.depth = saved;
        }
    } restore;
    arena.depth = depth;
    return at(site, [&] { return direct_call(*rule, fn, a, b, site, false); });
}

transient::Word transient::selected(P self, Method method, Word env, Word a, Word b, Space& caller,
                                    Site performed, RequestEntry entry) {
    return at(performed, [&]() -> Word {
        Depth depth;
        Scope scope;
        if (entry != RequestEntry::general && caller.depth + 1 == arena.depth) {
            auto result = direct_request(self, method, env, a, b, caller, entry);
            if (result)
                scope.mark = arena.values.size();
            return result;
        }
        Active active(self);
        const auto answer = execute(method, self, env, a, b, true, &caller);
        if (!answer)
            return 0;
        auto result = *answer;
        if (!result) {
            if (!active.next.right)
                throw std::logic_error("missing resumed request result");
            active.resumed = true;
            result = reinterpret_cast<Word>(keep(restart(active, scope)));
        }
        // A returned view can borrow any handle allocated by this child.
        // Transfer their lifetime to the enclosing equation's scope.
        scope.mark = arena.values.size();
        return result;
    });
}
HAP_ENTRY P hp_call(P fn, P a, P b, Site site) {
    return at(site, [&] { return call_value(fn, a, b, site).publish(); });
}
HAP_ENTRY void hp_call_slot(P fn, P a, P b, Site site, IntegerSlot* out) {
    at(site, [&] { *out = call_value(fn, a, b, site); });
}
namespace {
#ifdef _MSC_VER
__declspec(noinline)
#else
[[gnu::noinline]]
#endif
bool ordinary_monad(P fn, P b, Site site, IntegerSlot* out) {
    hp_call_slot(fn, nullptr, b, site, out);
    return true;
}
} // namespace
// Only a declined native method returns false. Ordinary dispatch already
// runs the original equation when its own guard fails, so it always
// finishes the call before returning to the compiled caller.
HAP_ENTRY bool hp_monad_slot(P fn, P b, Site site, IntegerSlot* out) {
    const auto* layout = columns::current;
    if (layout && b && fn->kind == Kind::verb && fn->scalar() && !fn->form && fn->payload &&
        b->kind == Kind::record && b->scalar() && !b->form) {
        const auto* entry = fn->payload->get_if<Closure>();
        if (entry && entry->columns == layout->method && layout->accepts(b->payload.get()) &&
            !debug_attached && *layout->depth + 65 < call_depth_limit)
            return layout->evaluate(*out);
    }
    return ordinary_monad(fn, b, site, out);
}
HAP_ENTRY void hp_resume_monad(P fn, P b, Site site, IntegerSlot* out) {
    at(site, [&] { *out = {direct_call(fn->get<Closure>()->rules.front(), fn, nullptr, b, site), 0}; });
}
// The physical request has already run. Resume its single captured
// consumer at the original call depth and preserve any failure value.
P map_reply(P wrapper, const V& reply, Site site) {
    return result(site, [&] {
        Scope scope;
        Depth depth;
        const auto& env = wrapper->get<Closure>()->rules.at(0).env;
        auto& consumer =
            env.kind == Kind::record ? env.get<Fields>().begin()->second : env.get<Cells>().at(0);
        return invoke(consumer, nullptr, &reply, site);
    });
}
HAP_ENTRY P hp_widen_tag(P fn, P b, Site fields, Site site) {
    return result(site, [&] {
        if (arena.depth < call_depth_limit && !b->form && b->kind == Kind::record && b->scalar()) {
            const auto& row = b->get<Fields>();
            const std::string_view from(fields);
            if (row.size() == 1 && row.begin()->first == from) {
                const auto& x = row.begin()->second;
                if (!x.form && fixed(x.kind))
                    return tag(fields + from.size() + 1, widen_fixed(x));
            }
        }
        return invoke(*fn, nullptr, b, site);
    });
}
HAP_ENTRY P hp_perform(P, P task, P, Site site) {
    return result(site, [&] { return perform(*task, site); });
}
// The generated caller keeps the verb and both arguments live across
// performance. Select at the construction site. Run at the performance
// site. A pure builder may return an arbitrary request, so retain the
// ordinary two-step semantics for that case.
V invoke_now(P fn, P a, P b, Site call, Site performed, ReplyMode mode) {
    return at(call, [&] {
        if (fn->kind == Kind::verb && fn->scalar() && !fn->form) {
            const auto& impl = *fn->get<Closure>();
            if (impl.operation && impl.request) {
                // Native request closures check their lease and write
                // scope in the operation itself. A delayed call leaves
                // the construction depth before entering that operation.
                {
                    Depth depth;
                    if (form_query(a, b, nullptr))
                        throw std::invalid_argument("a form query cannot perform a request");
                }
                return at(performed, [&] { return impl.operation(a, b, performed); });
            }
            if (!impl.operation && !impl.rules.empty() && impl.rules.front().effect) {
                Depth depth;
                auto rule = select_rule(impl, a, b);
                if (rule->effect) {
                    if (form_query(a, b, rule))
                        throw std::invalid_argument("a form query cannot perform a request");
                    return at(performed, [&] { return call_rule(*rule, fn, a, b, performed); });
                }
            }
        }
        auto request = invoke(*fn, a, b, call);
        if (mode == ReplyMode::either && request.kind != Kind::request)
            return request;
        return at(performed, [&] { return perform(request, performed); });
    });
}
HAP_ENTRY P hp_call_now(P fn, P a, P b, Site call, Site performed) {
    return keep(invoke_now(fn, a, b, call, performed, ReplyMode::request));
}
namespace {
// A literal equation is independent of the current cell. Populate each
// slot on its first match so even a failed literal keeps its source index.
// Never cache a computed body or a residual depending on the input.
V text_each(P fn, P b, const Callable& impl, Site site, const Repeated* plan = nullptr) {
    std::vector<std::optional<V>> values(impl.rules.size());
    const auto& input = b->get<Strings>();
    const auto& table = impl.cases->lookup;
    const auto* counts = plan ? &plan->counts.get<Numbers>() : nullptr;
    const auto& frame = plan ? plan->shape : b->shape;
    CellResults results;
    size_t index = 0;
    for (size_t i = 0; i < input.size(); ++i) {
        size_t copies = counts ? (*counts)[i].n.unsigned64() : 1;
        if (!copies)
            continue;
        const auto it = table.find(input[i]);
        if (it != table.end() && it->second != unknown && impl.rules[it->second].literal) {
            Scope scope;
            if (arena.current_index == unknown)
                arena.current_index = index;
            auto& item = values[it->second];
            if (!item)
                item = invoke(*fn, nullptr, &impl.rules[it->second].right, site);
            if (!counts) {
                while (i + copies < input.size() && input[i + copies] == input[i])
                    ++copies;
                i += copies - 1;
            }
            results.append_literal(index, frame, *item, copies);
            index += copies;
        } else {
            for (size_t j = 0; j < copies; ++j, ++index) {
                Scope scope;
                if (arena.current_index == unknown)
                    arena.current_index = index;
                auto item = text(input[i]);
                results.append_cell(index, frame, invoke(*fn, nullptr, &item, site));
            }
        }
    }
    return std::move(results.out);
}
const Callable* literal_cases(P fn) {
    if (fn->kind != Kind::verb || !fn->scalar() || fn->form)
        return nullptr;
    const auto& impl = *fn->get<Closure>();
    return impl.cases && impl.cases->literals ? &impl : nullptr;
}
V map_cells(P a, P b, P fn, Site site) {
    if (!a && b->kind == Kind::text && !b->form && b->size() >= 8)
        if (const auto* impl = literal_cases(fn))
            return text_each(fn, b, *impl, site);
    return each(*fn, a, b, site);
}
} // namespace
HAP_ENTRY P hp_each(P a, P b, P fn, Site site) {
    return result(site, [&] { return map_cells(a, b, fn, site); });
}
HAP_ENTRY P hp_repeat_each(P, P data, P fn, Site site) {
    return result(site, [&] {
        const auto& plan = repeated(data);
        if (plan.compressed())
            if (const auto* impl = literal_cases(fn))
                return text_each(fn, &plan.source, *impl, site, &plan);
        const auto materialized = plan.expand();
        return map_cells(nullptr, &materialized, fn, site);
    });
}
} // namespace hap::rt

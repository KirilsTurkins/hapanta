#include "array/array.hpp"
#include "core/accumulator.hpp"

#include <algorithm>

namespace hap::rt {
namespace {
// A private value, never exposed by the language. A sparse source keeps
// the original cells and exclusive ends, including empty runs. A dense
// source uses ordinary storage so short runs can use the regular loops.
struct Runs final : Opaque {
    V cells;
    Shape axes;
    std::vector<size_t> ends;
    explicit Runs(V data) : cells(std::move(data)), axes(cells.shape) {}
    bool packed() const {
        return !ends.empty();
    }
};
using Plan = std::shared_ptr<Runs>;
V wrap(Plan plan) {
    return stored(Kind::opaque, Resource(std::move(plan)));
}
const Runs& unpack(P x) {
    auto p = dynamic_cast<const Runs*>(x->get<Resource>().get());
    if (!p)
        throw std::logic_error("invalid replication plan");
    return *p;
}

V start(const V& counts, const V& x) {
    auto axes = repeat_shape(counts, x);
    const auto n = axes.front().length;
    if (counts.form || x.form || n / 2 <= counts.size())
        return wrap(std::make_shared<Runs>(repeat(counts, x)));
    auto data = std::make_shared<Runs>(x);
    data->axes = std::move(axes);
    data->ends.reserve(counts.size());
    size_t end = 0;
    for (const auto& c : counts.get<Numbers>()) {
        end += c.n.unsigned64();
        data->ends.push_back(end);
    }
    return wrap(std::move(data));
}

struct Cursor {
    const Runs* plan;
    P cells;
    size_t index = 0;
    explicit Cursor(P x)
        : plan(x && x->kind == Kind::opaque ? &unpack(x) : nullptr), cells(plan ? &plan->cells : x) {}
    bool packed() const {
        return plan && plan->packed();
    }
    const Shape& axes() const {
        return plan ? plan->axes : cells->shape;
    }
    size_t advance(size_t i, size_t n) {
        if (!plan)
            return n; // scalar
        if (!packed()) {
            index = i;
            return i + 1;
        }
        while (plan->ends[index] <= i)
            ++index;
        return plan->ends[index];
    }
};

template <class T, class F> V intersect(Cursor l, Cursor r, Kind k, Shape axes, Site s, F apply) {
    using Buffer = std::vector<T>;
    const auto n = axes.front().length;
    const auto* a = l.cells ? l.cells->get<Buffer>().data() : nullptr;
    const auto* b = r.cells->get<Buffer>().data();
    const T zero{};
    Buffer values;
    std::vector<size_t> ends;
    const auto capacity = std::min(n, (l.cells ? l.cells->size() : 0) + r.cells->size());
    values.reserve(capacity);
    ends.reserve(capacity);
    // Each aligned segment ends at the earlier of the two boundaries.
    // Report failures in logical coordinates, including when a source
    // has zero counts and its corresponding value would fail.
    for (size_t i = 0; i < n;) {
        const auto next = std::min(l.advance(i, n), r.advance(i, n));
        try {
            values.push_back(apply(a ? a[l.index] : zero, b[r.index]));
        } catch (const std::exception& e) {
            fault(s, e.what(), i);
        }
        ends.push_back(next);
        i = next;
    }
    auto compact = axes;
    compact.front().length = values.size();
    auto out = std::make_shared<Runs>(stored(k, std::move(values), std::move(compact)));
    out->axes = std::move(axes);
    if (ends.size() != n)
        out->ends = std::move(ends);
    return wrap(std::move(out));
}

V map_runs(Math op, P a, P b, Site site) {
    Cursor l(a), r(b);
    if (!l.packed() && !r.packed())
        return wrap(std::make_shared<Runs>(math(op, l.cells, *r.cells, site)));
    auto axes = a ? agree(l.axes(), r.axes()) : r.axes();
    const auto k = result_kind(op, a ? l.cells->kind : Kind::any, r.cells->kind);
    if ((a && l.cells->form) || r.cells->form)
        return wrap(std::make_shared<Runs>(form(k, std::move(axes))));
    if (k == Kind::i32)
        return intersect<int32_t>(l, r, k, std::move(axes), site,
                                  [op](int32_t x, int32_t y) { return checked_i32(op, x, y); });
    return intersect<Exact>(l, r, k, std::move(axes), site,
                            [=](const Exact& x, const Exact& y) { return number_op(op, x, y); });
}

template <class T, class F> void visit(const Runs& plan, F f) {
    const auto& values = plan.cells.get<std::vector<T>>();
    size_t first = 0;
    for (size_t i = 0; i < plan.ends.size(); ++i) {
        const auto end = plan.ends[i];
        if (end > first)
            f(values[i], first, end - first);
        first = end;
    }
}

V fold_runs(Math op, P seed, const Runs& data, const char* axis, Site site) {
    if (!data.packed())
        return reduce(Reduction::fold, op, seed, data.cells, axis, site);
    (void)axis_index(data.axes, axis);
    const auto kind = data.cells.kind;
    const auto k = result_kind(op, seed ? seed->kind : kind, kind);
    if (seed && (!seed->scalar() || seed->kind != k))
        throw std::invalid_argument("expected a scalar seed of the element form");
    if (seed && seed->form)
        return form(k);
    // Every packed reduction is nonempty. An extremum only needs
    // one visit per run. Equal checked increments are monotone, so
    // distance to the nearer bound gives the exact first bad index.
    if (k == Kind::i32) {
        int64_t total = seed ? seed->get<Ints>()[0] : 0;
        visit<int32_t>(data, [&](int64_t value, size_t i, size_t count) {
            if (op != Math::add) {
                if (!seed && !i)
                    total = value;
                else
                    total = op == Math::min ? std::min(total, value) : std::max(total, value);
            } else if (value) {
                const auto safe = static_cast<size_t>(value > 0 ? (INT32_MAX - total) / value
                                                                : (INT32_MIN - total) / value);
                if (count > safe)
                    fault(site, "i32 overflow", i + safe);
                total += value * static_cast<int64_t>(count);
            }
        });
        return stored(k, Ints{static_cast<int32_t>(total)});
    }
    if (op == Math::add && k == Kind::integer) {
        ExactSum total(0);
        if (seed)
            total.add(seed->get<Numbers>()[0].n);
        visit<Exact>(data, [&](const Exact& value, size_t, size_t count) {
            total.product(value.n, Integer::natural(count));
        });
        return stored(k, Numbers{Exact(total.finish())});
    }
    Exact acc = seed ? seed->get<Numbers>()[0] : Exact{};
    visit<Exact>(data, [&](const Exact& value, size_t i, size_t count) {
        if (op == Math::add)
            acc = acc + value * Exact(Integer::natural(count));
        else if (!seed && !i)
            acc = value;
        else
            acc = number_op(op, acc, value);
    });
    return stored(k, Numbers{std::move(acc)});
}
} // namespace

HAP_ENTRY P hp_run_repeat(P a, P b, P, Site s) {
    return result(s, [&] { return start(*a, *b); });
}
HAP_ENTRY P hp_run_check(P x, P spec, P, Site s) {
    return result(s, [&] {
        const auto& plan = unpack(x);
        check_form(form(plan.cells.kind, plan.axes), *spec);
        return *x;
    });
}
HAP_ENTRY P hp_run_length(P, P x, P, Site s) {
    return result(s, [&] {
        const auto n = unpack(x).axes.front().length;
        return n == unknown ? form(Kind::integer) : natural(n);
    });
}
HAP_ENTRY P hp_run_shape(P, P x, P, Site s) {
    return result(s, [&] {
        const auto n = unpack(x).axes.front().length;
        return n == unknown ? form(Kind::integer, vector_shape(1))
                            : stored(Kind::integer, Numbers{Exact(Integer::natural(n))}, vector_shape(1));
    });
}
#define RUN_MAP(name, op)                                                                                    \
    HAP_ENTRY P hp_run_##name(P a, P b, P, Site s) {                                                        \
        return result(s, [&] { return map_runs(Math::op, a, b, s); });                                       \
    }
RUN_MAP(add, add)
RUN_MAP(sub, sub)
RUN_MAP(mul, mul)
RUN_MAP(div, div)
RUN_MAP(min, min)
RUN_MAP(max, max)
RUN_MAP(abs, absolute)
RUN_MAP(neg, negate)
#undef RUN_MAP
#define RUN_FOLD(name, op)                                                                                   \
    HAP_ENTRY P hp_run_##name(P seed, P b, const char* axis, Site s) {                                      \
        return result(s, [&] { return fold_runs(Math::op, seed, unpack(b), axis, s); });                     \
    }
RUN_FOLD(fold_add, add)
RUN_FOLD(tree_add, add)
RUN_FOLD(fold_min, min)
RUN_FOLD(fold_max, max)
#undef RUN_FOLD
} // namespace hap::rt

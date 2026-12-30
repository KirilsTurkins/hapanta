#include "transform/loops/trace.hpp"
#include <numeric>

namespace hap::transform::loops {
namespace {
struct Fork {
    Ref test;
};
// Preserve sharing inside a trial. In particular, proving the rank of
// an argument may refine its term for every subsequent use in the rule.
struct Clone {
    std::map<const Term*, V> terms;
    V operator()(const V& x) {
        if (!x)
            return {};
        auto& copy = terms[x.get()];
        if (!copy) {
            require(terms.size() <= 2048);
            copy = std::make_shared<Term>(*x);
            copy->x = (*this)(x->x);
            copy->y = (*this)(x->y);
            copy->fn = (*this)(x->fn);
            for (auto& [key, field] : copy->fields)
                field = (*this)(field);
            for (auto& item : copy->cells)
                item = (*this)(item);
        }
        return copy;
    }
};
} // namespace

bool Trace::decide(const Builder& emit, Ref condition) {
    // All previously decided tests have flag type. Stop following
    // compound predicates at the budget and keep an ordinary branch.
    unsigned visits = 0;
    auto known = [&](auto&& self, Ref i) -> std::optional<int64_t> {
        if (++visits > 64)
            return {};
        auto v = emit[i];
        if (v.op == Code::literal)
            return v.value;
        if (auto q = facts.find(i); q != facts.end())
            return int64_t(q->second);
        if (v.op == Code::equal || v.op == Code::ne || v.op == Code::bit_and || v.op == Code::bit_or) {
            auto a = self(self, v.a), b = self(self, v.b);
            if (v.op == Code::bit_and && (a == 0 || b == 0))
                return 0;
            if (a && b) {
                if (v.op == Code::equal)
                    return *a == *b;
                if (v.op == Code::ne)
                    return *a != *b;
                return v.op == Code::bit_and ? *a & *b : *a | *b;
            }
        }
        return {};
    };
    if (auto k = known(known, condition))
        return *k != 0;
    if (cursor == path.size())
        throw Fork{condition};
    bool take = path[cursor++];
    if (emit[condition].op != Code::local)
        facts[condition] = take;
    return take;
}

// Move the installed private vector to the requested point in its
// history. Saving the preceding cell also handles repeated addresses
// and replacement edits that have no arithmetic inverse.
void Trace::install(Builder& emit, const Term& x, bool commit) {
    auto base = x.data.base;
    require(!final.contains(base) && !x.begin && !x.offset && x.stride == 1 && !x.merge);
    auto& history = applied[base];
    size_t common = 0;
    while (common < history.size() && common < x.pending.size() && history[common].patch == x.pending[common])
        ++common;
    while (history.size() > common) {
        auto [change, old] = history.back();
        emit.write(x.data, change.offset, old);
        history.pop_back();
    }
    for (auto j = common; j < x.pending.size(); ++j) {
        auto change = x.pending[j];
        if (!commit)
            history.push_back({change, emit.read(x.data, change.offset)});
        emit.write(x.data, change.offset, change.value);
    }
    if (commit)
        final.insert(base);
}

struct PathSearch {
    const Analysis& root;
    Builder emit;
    V function, state, row;
    std::vector<bool> path;
    unsigned nodes = 0, leaves = 0, cost = 0, bindings = 0;

    // Replay the already decided prefix to recover a symbolic environment
    // for the next arm. Identical instruction prefixes are emitted once.
    void visit(const Builder& parent, std::vector<Ref> ids) {
        require(++nodes <= 63 && path.size() <= 14);
        Analysis trial = root;
        Trace trace{path};
        trial.trace = &trace;
        Clone clone;
        auto initial = clone(state);
        Ref test = 0;
        try {
            trial.invoke(clone(function), initial, clone(row), initial);
        } catch (Fork fork) {
            test = fork.test;
        }
        cost += trial.steps - root.steps;
        require(trace.cursor == path.size() && cost <= 32000 && trial.loops == root.loops &&
                trial.revisions == root.revisions && trial.accessed == root.accessed);
        bindings = std::max(bindings, trial.bindings);
        auto& raw = trial.emit.plan;
        require(raw.inputs == root.emit.plan.inputs && raw.work.size() == root.emit.plan.work.size() &&
                raw.code.size() >= ids.size() && parent.position() == ids.size());
        for (auto j = root.emit.position(); j < parent.position(); ++j)
            require(raw.code[j] == parent[j]);
        bool assigning = false;
        for (Ref j = unsigned(ids.size()); j < raw.code.size(); ++j) {
            auto v = raw.code[j];
            bool pure =
                (v.op >= Code::add && v.op <= Code::narrow8) || v.op == Code::literal || v.op == Code::read;
            // All assignments are parallel copies at the end of a
            // complete step. No decision can depend on a changing local.
            if (v.op == Code::assign)
                assigning = true;
            else
                require(!assigning &&
                        (pure || v.op == Code::write || v.op == Code::check || v.op == Code::copy));
            require(v.a < ids.size() && v.b < ids.size() && v.c < ids.size());
            v.a = ids[v.a];
            v.b = ids[v.b];
            v.c = ids[v.c];
            ids.push_back(emit.put(v, pure));
        }
        if (!test) {
            for (auto& [port, edits] : trace.applied)
                require(trace.final.contains(port));
            ++leaves;
            return;
        }
        require(!assigning && test < ids.size());
        emit.when(ids[test]);
        path.push_back(true);
        visit(trial.emit, ids);
        emit.otherwise();
        path.back() = false;
        visit(trial.emit, std::move(ids));
        path.pop_back();
        emit.end();
    }
};

bool Analysis::split_step(V fn, V state, V row) {
    if (trace || paths || emit.position() > 2048)
        return false;
    try {
        PathSearch search{*this, emit, fn, state, row};
        std::vector<Ref> ids(emit.position());
        std::iota(ids.begin(), ids.end(), 0u);
        search.visit(emit, std::move(ids));
        emit = std::move(search.emit);
        bindings = search.bindings;
        paths = search.leaves;
        return true;
    } catch (const Decline&) {
        // The general version merger handles escaped state, nested loops
        // and guard trees above the compile-time exploration budget.
        return false;
    }
}
} // namespace hap::transform::loops

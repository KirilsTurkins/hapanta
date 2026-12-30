#include "transform/loops/rewrite.hpp"
#include <set>
#include <tuple>

namespace hap::transform::loops {
namespace {
using enum Code;
struct Branch {
    unsigned incoming, yes = 0;
};
// Can a local be replaced by the ordinal of the surrounding loop?
// At every join bit one denotes a possible path before the increment,
// bit two a possible path afterwards. Every exit must have exactly one
// increment. No use may observe an already incremented counter.
bool ordinal(const Steps& code, Ref id, Ref begin, Ref finish) {
    if (id >= begin || code[code[id].a] != LoopStep{literal})
        return false;
    std::vector<Branch> branches;
    unsigned paths = 1;
    for (auto j = begin + 1; j < finish; ++j) {
        auto v = code[j];
        if ((paths & 2) && (v.a == id || v.b == id || v.c == id))
            return false;
        if (v.op == range || v.op == repeat || v.op == leave_if)
            return false;
        if (v.op == when)
            branches.push_back({paths});
        else if (v.op == otherwise) {
            branches.back().yes = paths;
            paths = branches.back().incoming;
        } else if (v.op == end) {
            auto b = branches.back();
            branches.pop_back();
            paths |= b.yes ? b.yes : b.incoming;
        } else if (v.op == assign && v.a == id) {
            auto value = code[v.b];
            if (v.b <= begin || value.op != add || value.a != id ||
                code[value.b] != LoopStep{literal, 0, 0, 0, 1})
                return false;
            paths = 2;
        }
    }
    return paths == 2;
}
struct Counter {
    Ref first = 0, last = 0, loop = 0;
};
std::vector<Counter> counters(const Steps& code) {
    std::vector<Counter> result(code.size());
    std::vector<Ref> stack, close(code.size());
    unsigned guards = 0;
    for (Ref i = 1; i < code.size(); ++i) {
        auto v = code[i];
        if (v.op == when)
            ++guards;
        if (v.op == end)
            --guards;
        if (v.op == range)
            stack.push_back(guards || !stack.empty() ? 0u : i);
        if (v.op == next) {
            close[stack.back()] = i;
            stack.pop_back();
        }
        if (v.op == assign) {
            auto& dst = result[v.a];
            if (!dst.first) {
                dst.first = i;
                dst.loop = stack.empty() ? 0u : stack.back();
            }
            dst.last = i;
        }
    }
    for (Ref j = 1; j < code.size(); ++j) {
        auto& dst = result[j];
        if (dst.loop && (dst.last >= close[dst.loop] || !ordinal(code, j, dst.loop, close[dst.loop])))
            dst.loop = 0;
    }
    return result;
}

struct Facts {
    using Key = std::tuple<Code, Ref, Ref, Ref, int64_t>;
    std::map<Key, Ref> expressions;
    std::map<std::pair<Ref, Ref>, Ref> cells;
    std::set<Ref> checks;
    std::map<Ref, Ref> below;
};
struct Reduce : Rewrite {
    const LoopPlan& plan;
    Facts facts;
    std::vector<Facts> scopes;
    std::vector<Counter> vars;
    std::vector<Ref> loops;
    std::map<Ref, std::vector<Ref>> cursors;
    explicit Reduce(const LoopPlan& p) : Rewrite(p.code), plan(p), vars(counters(code)) {
        for (Ref j = 1; j < vars.size(); ++j)
            if (vars[j].loop)
                cursors[vars[j].loop].push_back(j);
    }
    bool fixed(Ref id) const {
        return out[id].op != local;
    }
    bool literal_is(Ref id, int64_t x) const {
        return out[id].op == literal && out[id].value == x;
    }
    // A validated row number bounds every field in a full row,
    // including rows selected indirectly through another column.
    bool in_row(Ref id, Ref extent) const {
        auto at = out[id];
        int64_t offset = 0;
        if (at.op == add && out[at.b].op == literal) {
            offset = out[at.b].value;
            at = out[at.a];
        }
        if (at.op != mul || out[at.b].op != literal || offset < 0 || offset >= out[at.b].value)
            return false;
        auto found = facts.below.find(at.a);
        if (found == facts.below.end())
            return false;
        auto count = out[found->second];
        return count.op == quotient && count.a == extent && literal_is(count.b, out[at.b].value);
    }
    void memory(Ref i, LoopStep v) {
        if (v.op == read && fixed(v.b)) {
            auto [entry, fresh] = facts.cells.emplace(std::pair{v.a, v.b}, unsigned(out.size()));
            if (!fresh) {
                ids[i] = entry->second;
                return;
            }
        }
        if (v.op == write) {
            // Different expressions may denote the very same index.
            // Every store invalidates all older loads of this column.
            std::erase_if(facts.cells, [&](auto& p) { return p.first.first == v.a; });
            auto type = plan.element(unsigned(out[v.a].value));
            if (fixed(v.b) && fixed(v.c) && (type == Type::i64 || type == Type::integer))
                facts.cells[{v.a, v.b}] = v.c;
        }
        insert(i, v);
    }
    void lower(Ref i) {
        auto v = step(i);
        if ((v.op == local && (!vars[i].first || vars[i].loop) && fixed(v.a)) ||
            (v.op == copy && fixed(v.a))) {
            ids[i] = v.a;
            return;
        }
        if (v.op == assign && vars[code[i].a].loop)
            return;
        if (v.op == range || v.op == when) {
            scopes.push_back(facts);
            if (v.op == range) {
                facts.cells.clear();
                loops.push_back(i);
                facts.below[unsigned(out.size())] = v.a;
                for (auto id : cursors[i])
                    ids[id] = unsigned(out.size());
            }
        } else if (v.op == otherwise)
            facts = scopes.back();
        else if (v.op == end || v.op == next) {
            facts = std::move(scopes.back());
            scopes.pop_back();
            facts.cells.clear();
            if (v.op == next) {
                auto loop = loops.back();
                loops.pop_back();
                for (auto id : cursors[loop])
                    ids[id] = ids[code[loop].a];
            }
        } else if (v.op == span)
            facts.cells.clear();
        else if (v.op == read || v.op == write)
            return memory(i, v);
        else if (v.op == check && fixed(v.a)) {
            if (!facts.checks.insert(v.a).second)
                return;
            auto test = out[v.a];
            if (test.op == equal && test.a == test.b)
                return;
            if (test.op == lt && fixed(test.a) && fixed(test.b)) {
                if (in_row(test.a, test.b) || (facts.below.contains(test.a) && facts.below[test.a] == test.b))
                    return;
                facts.below[test.a] = test.b;
            }
        } else if (v.op >= add && v.op <= narrow8 && fixed(v.a) && fixed(v.b) && fixed(v.c)) {
            auto [at, fresh] =
                facts.expressions.emplace(Facts::Key{v.op, v.a, v.b, v.c, v.value}, unsigned(out.size()));
            if (!fresh) {
                ids[i] = at->second;
                return;
            }
        }
        insert(i, v);
    }
};
} // namespace
void simplify(LoopPlan& plan) {
    if (plan.recursive || !plan.aggregates.empty())
        return;
    Reduce reduction(plan);
    for (Ref i = 1; i < plan.code.size(); ++i)
        reduction.lower(i);
    plan.code = std::move(reduction.out);
    require(plan.valid());
}
} // namespace hap::transform::loops

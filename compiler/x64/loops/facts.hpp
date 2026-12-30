#pragma once
#include "x64/loops/subscripts.hpp"
#include "x64/loops/linear.hpp"
#include <algorithm>
#include <limits>
#include <utility>
#include <vector>

namespace hap::x64::loops {
namespace proof {
// Closed intervals over signed machine words. Widen to the whole
// domain whenever either endpoint could overflow. All endpoint
// computations themselves must be defined in the compiler process.
struct Interval {
    int64_t lo = INT64_MIN, hi = INT64_MAX;
    bool inside(Interval other) const {
        return lo >= other.lo && hi <= other.hi;
    }
    bool known() const {
        return lo == hi;
    }
    static Interval of(loop::Element type) {
        using enum loop::Element;
        if (type == i32)
            return {INT32_MIN, INT32_MAX};
        if (type == u8)
            return {0, 255};
        if (type == flag)
            return {0, 1};
        return {};
    }
    static uint64_t magnitude(int64_t v) {
        return v < 0 ? uint64_t(0) - uint64_t(v) : uint64_t(v);
    }
    uint64_t maximum() const {
        return std::max(magnitude(lo), magnitude(hi));
    }
};
inline Interval arithmetic(Op op, Interval a, Interval b, bool& proved) {
    switch (op) {
    case Op::add:
        if ((b.lo < 0 && a.lo < INT64_MIN - b.lo) || (b.hi > 0 && a.hi > INT64_MAX - b.hi))
            return {};
        proved = true;
        return {a.lo + b.lo, a.hi + b.hi};
    case Op::sub:
        if ((b.hi > 0 && a.lo < INT64_MIN + b.hi) || (b.lo < 0 && a.hi > INT64_MAX + b.lo))
            return {};
        proved = true;
        return {a.lo - b.hi, a.hi - b.lo};
    case Op::mul: {
        auto max = a.maximum();
        if (max && b.maximum() > uint64_t(INT64_MAX) / max)
            return {};
        proved = true;
        auto [lo, hi] = std::minmax({a.lo * b.lo, a.lo * b.hi, a.hi * b.lo, a.hi * b.hi});
        return {lo, hi};
    }
    case Op::minimum:
        return {std::min(a.lo, b.lo), std::min(a.hi, b.hi)};
    case Op::maximum:
        return {std::max(a.lo, b.lo), std::max(a.hi, b.hi)};
    case Op::bit_and:
        if (a.lo >= 0 || b.lo >= 0)
            return {0, std::min(a.lo >= 0 ? a.hi : INT64_MAX, b.lo >= 0 ? b.hi : INT64_MAX)};
        return {};
    case Op::bit_or:
    case Op::bit_xor:
        if (a.inside({0, 1}) && b.inside({0, 1}))
            return {0, 1};
        return {};
    case Op::quotient:
        proved = a.lo >= 0 && b.lo > 0;
        if (b.lo > 0 && a.hi >= 0)
            return {0, a.hi / b.lo};
        return {};
    case Op::residue:
        proved = a.lo >= 0 && b.lo > 0;
        if (b.lo > 0)
            return {0, b.hi - 1};
        return {};
    default:
        return {};
    }
}
inline Interval compare(Op op, Interval a, Interval b) {
    if (op == Op::gt || op == Op::ge) {
        std::swap(a, b);
        op = op == Op::gt ? Op::lt : Op::le;
    }
    if (op == Op::lt) {
        if (a.hi < b.lo)
            return {1, 1};
        if (a.lo >= b.hi)
            return {0, 0};
    } else if (op == Op::le) {
        if (a.hi <= b.lo)
            return {1, 1};
        if (a.lo > b.hi)
            return {0, 0};
    } else if (a.hi < b.lo || b.hi < a.lo)
        return op == Op::ne ? Interval{1, 1} : Interval{0, 0};
    else if (a.known() && b.known())
        return op == Op::equal ? Interval{1, 1} : Interval{0, 0};
    return {0, 1};
}
struct Fact {
    Interval bounds;
    // Arithmetic is representable, or the memory access lies in bounds.
    bool proved = false;
    bool linear = false;
    // An address may use the constant displacement of the instruction.
    Id index = 0;
    int32_t displacement = 0;
    unsigned scale = 0;
    bool fused = false;
    Id bucket_index = 0;
    unsigned bins = 0;
};

class Analysis {
    const ir::LoopPlan& plan;
    const std::vector<ir::LoopStep>& code;
    std::vector<Fact>& out;
    std::vector<Interval> current;
    std::vector<std::pair<Id, Interval>> history;
    Subscripts subscripts;
    Linear linear;
    struct Scope {
        size_t intervals, bounds;
        Id test;
    };
    std::vector<Scope> frames;
    void enter(Id test = 0) {
        frames.push_back({history.size(), subscripts.mark(), test});
    }
    Interval extent(unsigned port) const {
        if (port < plan.inputs.size()) {
            auto& x = plan.inputs[port];
            return x.rank ? Interval{0, INT32_MAX} : Interval::of(x.type);
        }
        auto& x = plan.work.at(port - plan.inputs.size());
        return {x.minimum || x.maximum != UINT32_MAX ? 0 : int64_t(x.constant),
                x.scale ? INT64_MAX : int64_t(x.constant)};
    }
    // A check only constrains immutable facts. A loop-local register
    // may be reassigned before another use, even within the same arm.
    void refine(Id test, bool truth, unsigned depth = 0) {
        if (depth > 6)
            return;
        auto v = code[test];
        if ((v.op == Op::bit_and && truth) || (v.op == Op::bit_or && !truth)) {
            refine(v.a, truth, depth + 1);
            refine(v.b, truth, depth + 1);
        }
        if (v.op >= Op::lt && v.op <= Op::ge) {
            bool direct = (v.op == Op::lt || v.op == Op::le) == truth;
            subscripts.below(direct ? v.a : v.b, direct ? v.b : v.a,
                             (v.op == Op::lt || v.op == Op::gt) == truth);
        }
        if (v.op < Op::equal || v.op > Op::ge || code[v.a].op == Op::local || code[v.b].op != Op::literal)
            return;
        auto x = current[v.a];
        auto k = code[v.b].value;
        switch (v.op) {
        case Op::lt:
        case Op::ge:
            if ((v.op == Op::lt) == truth) {
                if (k == INT64_MIN)
                    return;
                x.hi = std::min(x.hi, k - 1);
            } else
                x.lo = std::max(x.lo, k);
            break;
        case Op::gt:
        case Op::le:
            if ((v.op == Op::gt) == truth) {
                if (k == INT64_MAX)
                    return;
                x.lo = std::max(x.lo, k + 1);
            } else
                x.hi = std::min(x.hi, k);
            break;
        default:
            if ((v.op == Op::equal) == truth)
                x = {k, k};
            break;
        }
        if (x.lo <= x.hi && x.inside(current[v.a])) {
            history.emplace_back(v.a, current[v.a]);
            current[v.a] = x;
        }
    }
    void restore() {
        auto base = frames.back().intervals;
        subscripts.restore(frames.back().bounds);
        while (history.size() > base) {
            auto& [id, old] = history.back();
            current[id] = old;
            history.pop_back();
        }
    }
    Interval address_bounds(Id id, unsigned depth = 0) const {
        const auto v = code[id];
        if (depth >= 5 || (v.op != Op::add && v.op != Op::mul && v.op != Op::sub))
            return current[id];
        bool proved = false;
        auto x = arithmetic(v.op, address_bounds(v.a, depth + 1), address_bounds(v.b, depth + 1), proved);
        return x.inside(current[id]) ? x : current[id];
    }
    Interval memory(Id i) {
        auto v = code[i];
        auto port = unsigned(code[v.a].value);
        auto type = plan.element(port);
        auto index = v.b;
        auto at = code[index];
        auto range = address_bounds(index);
        auto width = type == loop::Element::u8 || type == loop::Element::flag ? 1
                     : type == loop::Element::i32                             ? 4
                                                                              : 8;
        auto& info = out[i];
        info.index = index;
        info.proved = range.lo >= 0 && range.hi < extent(port).lo;
        const auto row = subscripts.prove(index, port, [&](Id id) { return current[id].lo >= 0; });
        if (row.index) {
            info.proved = true;
            if ((width << row.shift) <= 8 && row.displacement <= INT32_MAX / width) {
                info.index = row.index;
                info.displacement = int32_t(row.displacement * width);
                info.scale = row.shift;
            }
        }
        if (!info.proved && range.lo >= 0 && linear.in_port(index, port))
            info.proved = info.linear = true;
        if (info.proved && info.index == index && at.op == Op::add && code[at.b].op == Op::literal &&
            code[at.a].op != Op::local) {
            auto k = code[at.b].value;
            if (k >= INT32_MIN / width && k <= INT32_MAX / width) {
                info.index = at.a;
                info.displacement = int32_t(k * width);
            }
        }
        // Private flag vectors are byte storage. Only the input port
        // contract guarantees canonical flags here.
        if (type == loop::Element::flag && port >= plan.inputs.size())
            type = loop::Element::u8;
        return Interval::of(type);
    }
    Interval step(Id i) {
        auto v = code[i];
        auto a = current[v.a], b = current[v.b];
        auto& info = out[i];
        using enum Op;
        switch (v.op) {
        case literal:
            return {v.value, v.value};
        case field:
            return extent(unsigned(v.value));
        case range: {
            enter();
            subscripts.below(i, v.a);
            return {0, std::max<int64_t>(0, std::min<int64_t>(a.hi, loop::fuel) - 1)};
        }
        case when:
            enter(v.a);
            refine(v.a, true);
            return {};
        case repeat:
            enter();
            return {};
        case otherwise:
            restore();
            refine(frames.back().test, false);
            return {};
        case end:
        case again:
        case next:
            restore();
            frames.pop_back();
            return {};
        case check:
            info.proved = a.lo > 0 || a.hi < 0;
            info.linear = out[v.a].linear && info.proved;
            refine(v.a, true);
            return {};
        case read:
        case write:
            return memory(i);
        case copy:
            return a;
        case choose:
            return {std::min(b.lo, current[v.c].lo), std::max(b.hi, current[v.c].hi)};
        case equal:
        case ne:
        case lt:
        case le:
        case gt:
        case ge: {
            auto known = compare(v.op, a, b);
            if (known.known() || v.op == equal || v.op == ne)
                return known;
            if (v.op == gt || v.op == ge)
                std::swap(v.a, v.b);
            auto strict = v.op == lt || v.op == gt;
            if (subscripts.ordered(v.a, v.b, strict))
                return {1, 1};
            if (linear.ordered(v.a, v.b, strict)) {
                info.linear = true;
                return {1, 1};
            }
            return known;
        }
        case quotient: {
            // i ranges over exactly [0,n). A fixed-point multiply
            // gives floor(k*i/n), also when n is smaller than k.
            auto product = code[v.a];
            if (product.op == mul) {
                auto iota = product.a, bins = product.b;
                if (code[iota].op == literal)
                    std::swap(iota, bins);
                if (code[iota].op == range && code[iota].a == v.b && code[bins].op == literal &&
                    code[bins].value > 0 && code[bins].value < 4096) {
                    info.bucket_index = iota;
                    info.bins = unsigned(code[bins].value);
                    info.proved = true;
                    return {0, code[bins].value - 1};
                }
            }
            return arithmetic(v.op, a, b, info.proved);
        }
        case narrow32:
        case narrow8: {
            auto word = Interval::of(v.op == narrow8 ? loop::Element::u8 : loop::Element::i32);
            info.proved = a.inside(word);
            return info.proved ? a : word;
        }
        default:
            return arithmetic(v.op, a, b, info.proved);
        }
    }

  public:
    Analysis(const ir::LoopPlan& p, std::vector<Fact>& facts)
        : plan(p), code(p.code), out(facts), current(p.code.size()), subscripts(code), linear(p) {}
    void inspect() {
        std::vector<unsigned> users(code.size());
        for (Id i = 1; i < code.size(); ++i) {
            auto v = code[i];
            for (Id x : {v.a, v.b, v.c})
                ++users[x];
            out[i].bounds = current[i] = step(i);
        }
        for (Id i = 2; i < code.size(); ++i) {
            auto v = code[i];
            if ((v.op == Op::check || v.op == Op::when || v.op == Op::leave_if) && v.a == i - 1 &&
                users[v.a] == 1 && code[v.a].op >= Op::equal && code[v.a].op <= Op::ge)
                out[i].fused = true;
        }
    }
};
inline std::vector<Fact> analyze(const ir::LoopPlan& plan) {
    std::vector<Fact> result(plan.code.size());
    Analysis(plan, result).inspect();
    return result;
}
} // namespace proof
} // namespace hap::x64::loops

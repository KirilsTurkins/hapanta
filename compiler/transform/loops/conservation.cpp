#include "transform/loops/pipeline.hpp"
#include <set>

namespace hap::transform::loops {
namespace {
using enum Code;
// A linear form over immutable observations. Distinct loads always
// get distinct symbols. Symbol zero is the cell at iteration entry.
struct Sum {
    std::map<Ref, int64_t> terms;
    bool operator==(const Sum&) const = default;
    Sum combine(const Sum& y, int sign) const {
        auto z = *this;
        for (auto [ref, k] : y.terms) {
            auto& term = z.terms[ref];
            term += sign * k;
            require(term >= -65536 && term <= 65536);
            if (!term)
                z.terms.erase(ref);
        }
        require(z.terms.size() <= 32);
        return z;
    }
};

// The input cells are zero or widened bytes. Prove a fixed partition
// returns to its entry value across every live leaf. Roles outside it
// may alias one another freely. A conflict with the partition declines
// the whole private loop and the ordinary program runs on intact inputs.
struct Conservation : Rewrite {
    const LoopPlan& plan;
    const Ref cell;
    const int64_t port;
    Ref lower = 0, upper = 0;
    std::map<Ref, int64_t> maxima{{0, 255}};
    std::map<Ref, Sum> values;
    std::set<Ref> hidden, separate;
    Sum state{{{0, 1}}};
    unsigned writes = 0, decisions = 0;

    Conservation(const LoopPlan& p, Ref index, int64_t target)
        : Rewrite(p.code), plan(p), cell(index), port(target) {}

    bool octet(LoopStep v) const {
        return v.op == narrow8 || (v.op == read && plan.element(unsigned(code[v.a].value)) == Type::u8);
    }
    // A symbol is nonnegative and at most 2^30. With 32 terms and
    // coefficients through 2^16, all intermediate sums fit in 52 bits.
    std::pair<int64_t, int64_t> interval(const Sum& s) const {
        int64_t lo = 0, hi = 0;
        for (auto [ref, k] : s.terms)
            (k < 0 ? lo : hi) += k * maxima.at(ref);
        return {lo, hi};
    }
    Sum value(Ref ref, unsigned depth = 0) {
        require(depth < 32);
        if (auto it = values.find(ref); it != values.end())
            return it->second;
        auto v = code[ref];
        Sum data;
        if (v.op == add || v.op == sub)
            data = value(v.a, depth + 1).combine(value(v.b, depth + 1), v.op == add ? 1 : -1);
        else if (v.op == literal && !v.value) {
            // The empty form is zero.
        } else {
            int64_t bound = 0;
            if (v.op == mul) {
                auto a = interval(value(v.a, depth + 1));
                auto b = interval(value(v.b, depth + 1));
                require(a.first >= 0 && b.first >= 0 && a.second <= (1ll << 30) && b.second <= (1ll << 30));
                bound = a.second * b.second;
            } else if (v.op == literal)
                bound = v.value;
            else {
                require(octet(v));
                bound = 255;
            }
            require(bound >= 0 && bound <= (1ll << 30));
            maxima[ref] = bound;
            data.terms[ref] = 1;
        }
        values[ref] = data;
        return data;
    }
    Ref append(LoopStep v) {
        out.push_back(v);
        return unsigned(out.size() - 1);
    }
    void guard(Ref ref) {
        if (code[ref].op != local && !separate.insert(ref).second)
            return;
        auto x = ids[ref];
        require(x != 0);
        auto ok = append({lt, x, lower});
        if (upper) {
            auto high = append({ge, x, upper});
            ok = append({bit_or, ok, high});
        }
        append({check, ok});
    }
    void instruction(Ref i) {
        auto v = code[i];
        if ((v.op == read || v.op == write) && code[v.a].value == port) {
            if (v.b == cell) {
                if (v.op == read) {
                    hidden.insert(i);
                    values[i] = state;
                } else {
                    state = value(v.c);
                    ++writes;
                }
                return;
            }
            guard(v.b);
        }
        if (hidden.contains(v.a) || hidden.contains(v.b)) {
            if (v.op == add || v.op == sub) {
                value(i);
                hidden.insert(i);
                return;
            }
            require(v.op == lt || v.op == ge);
            auto [lo, hi] = interval(value(v.a).combine(value(v.b), -1));
            require(hi < 0 || lo >= 0);
            insert(i, {literal, 0, 0, 0, (hi < 0) == (v.op == lt)});
            ++decisions;
            return;
        }
        insert(i, step(i));
    }

    Ref block(Ref i, Ref finish, bool active, unsigned depth = 0) {
        require(depth < 64);
        while (i < finish) {
            auto v = code[i];
            if (v.op == otherwise || v.op == end)
                break;
            require(v.op != range && v.op != next);
            if (v.op != when) {
                if (active)
                    instruction(i);
                ++i;
                continue;
            }
            auto condition = active ? step(i).a : 0;
            auto test = out[condition];
            bool yes = active && (test.op != literal || test.value);
            bool no = active && (test.op != literal || !test.value);
            if (yes && no)
                insert(i, step(i));
            auto entry = state;
            auto start = separate;
            i = block(i + 1, finish, yes, depth + 1);
            auto first = state;
            state = entry;
            separate = start;
            if (i < finish && code[i].op == otherwise) {
                if (yes && no)
                    insert(i, step(i));
                i = block(i + 1, finish, no, depth + 1);
            }
            require(i < finish && code[i].op == end);
            if (yes && no) {
                require(first == state);
                insert(i, step(i));
            } else if (yes)
                state = first;
            separate = std::move(start);
            ++i;
        }
        return i;
    }

    LoopPlan prove(pipeline::Window loop) {
        auto slot = size_t(port) - plan.inputs.size();
        require(slot < plan.work.size());
        const auto& mem = plan.work[slot];
        require(mem.type == Type::integer && !mem.minimum && mem.maximum == UINT32_MAX && !mem.scale);
        auto at = code[cell];
        int64_t first = at.value, width = 1;
        if (at.op == add) {
            require(code[at.b].op == literal);
            first = code[at.b].value;
            auto offset = code[at.a];
            require(offset.op == residue && code[offset.b].op == literal);
            width = code[offset.b].value;
        } else
            require(at.op == literal);
        require(first >= 0 && first < mem.constant && width > 0 && width <= mem.constant - first);
        for (Ref i = 1; i < loop.first; ++i) {
            auto v = code[i];
            if (v.op == write && code[v.a].value == port) {
                auto from = code[v.c];
                require(octet(from) || (from.op == literal && from.value >= 0 && from.value <= 255));
            }
        }
        copy_until(1, loop.first);
        lower = append({literal, 0, 0, 0, first});
        if (first + width < mem.constant)
            upper = append({literal, 0, 0, 0, first + width});
        insert(loop.first, step(loop.first));
        const auto entry = state;
        require(block(loop.first + 1, loop.last, true) == loop.last && state == entry && writes >= 2);
        copy_until(loop.last, unsigned(code.size()));
        auto result = plan;
        result.code = std::move(out);
        require(result.valid());
        result.description += ", conserved private cells, writes=" + std::to_string(writes) +
                              ", resolved comparisons=" + std::to_string(decisions);
        return result;
    }
};
} // namespace
void conserve(LoopPlan& plan) {
    if (plan.recursive || !plan.aggregates.empty() || plan.work.empty() ||
        std::ranges::any_of(plan.code,
                            [](auto x) { return x.op == Code::successor || x.op == Code::gcd_sum; }))
        return;
    unsigned attempts = 0;
    for (auto loop : pipeline::windows(plan.code)) {
        std::map<std::pair<int64_t, Ref>, unsigned> candidates;
        for (auto i = loop.first + 1; i < loop.last; ++i) {
            auto v = plan.code[i];
            if (v.op == Code::write) {
                auto port = plan.code[v.a].value;
                if (plan.element(unsigned(port)) == Type::integer)
                    ++candidates[{port, v.b}];
            }
        }
        for (auto [key, count] : candidates) {
            if (count < 2)
                continue;
            if (++attempts > 16)
                return;
            try {
                plan = Conservation(plan, key.second, key.first).prove(loop);
                return;
            } catch (const Decline&) {
            }
        }
    }
}
} // namespace hap::transform::loops

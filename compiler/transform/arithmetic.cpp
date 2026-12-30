#include "transform/optimize.hpp"

#include <algorithm>
#include <tuple>

namespace hap::transform {
namespace {
using namespace ir;

// Floating graph rewriting happens after fusion, so a literal supplied to
// a library equation can specialize the inlined body too. The shape and
// ownership checks stay at the original call sites. No reassociation.
class Arithmetic {
    Kernel& k;
    const bool simplify;
    const unsigned fraction;
    const uint64_t sign, one, infinity;
    using Key = std::tuple<Op, unsigned, unsigned, uint64_t, unsigned>;
    std::map<Key, unsigned> seen;
    std::vector<Term> nodes;

    unsigned emit(Term t) {
        const auto id = static_cast<unsigned>(nodes.size());
        if (simplify) {
            const auto [it, inserted] = seen.try_emplace(Key{t.op, t.a, t.b, t.bits, t.c}, id);
            if (!inserted) {
                ++k.eliminated;
                return it->second;
            }
        }
        nodes.push_back(t);
        return id;
    }

    unsigned limit(Op op, unsigned a, unsigned b) {
        const bool low = op == Op::minimum;
        if (simplify && a == b) {
            ++k.simplified;
            return a;
        }
        if (nodes[b].op == Op::literal)
            std::swap(a, b);
        if (simplify && nodes[a].op == Op::literal) {
            // An ordered constant can never lose a NaN if we place it
            // first. Opposite zero signs still need explicit treatment.
            const auto bits = nodes[a].bits;
            const auto magnitude = bits & ~sign;
            if (magnitude <= infinity) {
                ++k.simplified;
                const auto r = emit({low ? Op::min_second : Op::max_second, a, b});
                if (!magnitude && low && bits)
                    return emit({Op::merge_bits, r, a});
                if (!bits && !low)
                    return emit({Op::abs, r});
                return r;
            }
        }
        // MIN in both directions retains a NaN in at least one result.
        // Bitwise union gives -0 for a mixed zero pair. Negating the
        // inputs and output switches to MAX including its zero rule.
        if (!low) {
            a = emit({Op::neg, a});
            b = emit({Op::neg, b});
        }
        const auto x = emit({Op::min_second, a, b});
        const auto y = emit({Op::min_second, b, a});
        const auto r = emit({Op::merge_bits, x, y});
        return low ? r : emit({Op::neg, r});
    }

    unsigned rewrite(Term t) {
        if (t.op == Op::minimum || t.op == Op::maximum)
            return limit(t.op, t.a, t.b);
        if (!simplify || !arity(t.op))
            return emit(t);
        const auto a = nodes[t.a], b = nodes[t.b];
        auto replace = [&](unsigned id) {
            ++k.simplified;
            return id;
        };
        if (t.op == Op::neg && a.op == Op::neg)
            return replace(a.a);
        if (t.op == Op::abs && a.op == Op::abs)
            return replace(t.a);
        if (t.op == Op::abs && a.op == Op::neg)
            return replace(emit({Op::abs, a.a}));
        if (t.op == Op::add) {
            // x + (+0) would change -0. Only -0 is neutral for addition.
            if (a.op == Op::literal && a.bits == sign)
                return replace(t.b);
            if (b.op == Op::literal && b.bits == sign)
                return replace(t.a);
        }
        if (t.op == Op::sub && b.op == Op::literal && !b.bits)
            return replace(t.a);
        if (t.op == Op::div && b.op == Op::literal) {
            const auto bits = b.bits & ~sign;
            const auto mantissa = (uint64_t{1} << fraction) - 1;
            // Both the power of two and its reciprocal must be normal.
            // The product and quotient then round the same exact value,
            // including when the final answer is subnormal or infinite.
            if (bits && bits < 2 * one && !(bits & mantissa)) {
                if (b.bits == one)
                    return replace(t.a);
                const auto reciprocal = emit({Op::literal, 0, 0, (b.bits & sign) | (2 * one - bits)});
                return replace(emit({Op::mul, t.a, reciprocal}));
            }
        }
        if (t.op == Op::mul) {
            if (a.op == Op::literal && a.bits == one)
                return replace(t.b);
            if (b.op == Op::literal && b.bits == one)
                return replace(t.a);
        }
        return emit(t);
    }

    static Term substitute(Term t, const std::vector<unsigned>& ids) {
        if (arity(t.op))
            t.a = ids.at(t.a);
        if (arity(t.op) >= 2)
            t.b = ids.at(t.b);
        if (arity(t.op) == 3)
            t.c = ids.at(t.c);
        return t;
    }

  public:
    Arithmetic(Kernel& kernel, bool enabled)
        : k(kernel), simplify(enabled), fraction(k.type == Element::f32 ? 23u : 52u),
          sign(uint64_t{1} << (k.type == Element::f32 ? 31 : 63)),
          one((k.type == Element::f32 ? 127ull : 1023ull) << fraction),
          infinity(2 * one + (uint64_t{1} << fraction)) {}

    void run() {
        std::vector<unsigned> ids;
        for (auto t : k.nodes)
            ids.push_back(rewrite(substitute(t, ids)));
        const auto result = ids.at(k.result);
        std::vector<bool> live(nodes.size(), !simplify);
        live[result] = true;
        for (size_t i = nodes.size(); i-- > 0;)
            if (live[i]) {
                const auto& t = nodes[i];
                if (arity(t.op))
                    live[t.a] = true;
                if (arity(t.op) >= 2)
                    live[t.b] = true;
                if (arity(t.op) == 3)
                    live[t.c] = true;
            }
        ids.resize(nodes.size());
        k.nodes.clear();
        for (size_t i = 0; i < nodes.size(); ++i)
            if (live[i]) {
                ids[i] = static_cast<unsigned>(k.nodes.size());
                k.nodes.push_back(substitute(nodes[i], ids));
            }
        k.sites.clear(); // only checked integer operations report a node
        k.result = ids[result];
    }
};
} // namespace
void arithmetic(ir::Kernel& k, bool simplify) {
    using ir::Algorithm;
    if (k.nodes.empty() || k.type == ir::Element::i32 || k.algorithm == Algorithm::window ||
        k.algorithm == Algorithm::outer_sum || k.algorithm == Algorithm::sliding_sum ||
        k.algorithm == Algorithm::row_sum || k.algorithm == Algorithm::weighted_rows)
        return;
    if (!simplify && std::none_of(k.nodes.begin(), k.nodes.end(),
                                  [](auto n) { return n.op == ir::Op::minimum || n.op == ir::Op::maximum; }))
        return;
    Arithmetic(k, simplify).run();
}
} // namespace hap::transform

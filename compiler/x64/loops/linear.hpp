#pragma once
#include "ir/loop.hpp"
#include <cstdint>
#include <utility>
#include <vector>

namespace hap::x64::loops::proof {
// If an integer expression has value x, its envelope records
//   factor*r + lo <= divisor*x <= factor*r + hi.
// r is an immutable SSA value or the value of an input port. Retaining
// the error of floor division lets the proof cover partial final rows.
class Linear {
    using Id = ir::LoopId;
    using Op = ir::LoopOp;
    struct Envelope {
        Id root = 0;
        int64_t factor = 1, divisor = 1, lo = 0, hi = 0;

        // All operations on two envelopes use at most two products
        // of bounded signed magnitudes, even before normalization.
        static constexpr auto limit = int64_t(INT32_MAX);
        Envelope bounded() const {
            if (factor > limit || divisor > limit || lo < -limit || hi > limit)
                return {};
            return *this;
        }
        Envelope offset(int64_t c) const {
            if (c < -limit || c > limit)
                return {};
            return Envelope{root, factor, divisor, lo + c * divisor, hi + c * divisor}.bounded();
        }
        Envelope times(int64_t k) const {
            if (k <= 0 || k > limit)
                return {};
            return Envelope{root, factor * k, divisor, lo * k, hi * k}.bounded();
        }
        Envelope floor(int64_t k) const {
            if (k <= 0 || k > limit)
                return {};
            return Envelope{root, factor, divisor * k, lo - (k - 1) * divisor, hi}.bounded();
        }
        // Substitute a known upper bound for the root of the left
        // operand. Only the upper endpoint is used after substitution.
        Envelope through(Envelope bound) const {
            return Envelope{bound.root, factor * bound.factor, divisor * bound.divisor,
                            factor * bound.lo + lo * bound.divisor, factor * bound.hi + hi * bound.divisor}
                .bounded();
        }
        bool below(Envelope b, bool strict) const {
            if (!root || root != b.root || factor * b.divisor != b.factor * divisor)
                return false;
            // x,y are integers, so x-y < 1 is sufficient for x <= y.
            return hi * b.divisor - b.lo * divisor < (strict ? 0 : divisor * b.divisor);
        }
    };
    const ir::LoopPlan& plan;
    std::vector<Envelope> terms;
    Envelope capacity(unsigned port) const {
        auto input = [&](unsigned i) { return Envelope{Id(plan.code.size() + i)}; };
        if (port < plan.inputs.size())
            return input(port);
        const auto& w = plan.work.at(port - plan.inputs.size());
        // Optional scratch can legitimately be empty. It is never a
        // witness for the capacity requested from the allocator.
        if (!w.scale || w.minimum || w.maximum != UINT32_MAX)
            return {};
        return input(w.port).floor(w.divisor).times(w.scale).offset(w.constant);
    }
    Envelope describe(ir::LoopStep v) const {
        using enum Op;
        if (v.op == field)
            return capacity(unsigned(v.value));
        if (v.op == narrow32 || v.op == narrow8 || v.op == copy)
            return terms[v.a];
        const auto& code = plan.code;
        if ((v.op == add || v.op == mul) && code[v.a].op == literal)
            std::swap(v.a, v.b);
        if (code[v.b].op != literal)
            return {};
        auto k = code[v.b].value;
        auto a = terms[v.a];
        if (v.op == add)
            return a.offset(k);
        if (v.op == sub && k != INT64_MIN)
            return a.offset(-k);
        if (v.op == mul)
            return a.times(k);
        if (v.op == quotient)
            return a.floor(k);
        return {};
    }
    bool compare(Envelope left, Envelope right, bool strict) const {
        if (!left.root || !right.root)
            return false;
        if (left.below(right, strict))
            return true;
        // A range index is only visible inside its loop. For i in
        // [0,n), replacing i by n-1 increases any positive multiple.
        if (left.root < plan.code.size()) {
            auto loop = plan.code[left.root];
            if (loop.op == Op::range)
                return left.through(terms[loop.a].offset(-1)).below(right, strict);
        }
        return false;
    }

  public:
    explicit Linear(const ir::LoopPlan& p) : plan(p), terms(p.code.size()) {
        for (Id i = 1; i < p.code.size(); ++i) {
            auto v = p.code[i];
            if (v.op == Op::local)
                continue;
            auto e = describe(v);
            // An unrecognized expression is still an immutable name.
            // In particular a copy of a mutable register is a snapshot.
            terms[i] = e.root ? e : Envelope{i};
        }
    }
    bool ordered(Id left, Id right, bool strict) const {
        return compare(terms[left], terms[right], strict);
    }
    bool in_port(Id index, unsigned port) const {
        return compare(terms[index], capacity(port), true);
    }
};
} // namespace hap::x64::loops::proof

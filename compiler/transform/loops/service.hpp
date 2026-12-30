#pragma once
#include "transform/loops/queues.hpp"

#include <map>
#include <set>
#include <tuple>

namespace hap::transform::loops::service {
// Normalized names of the two immutable index lists and their source.
// No source spelling survives this far.
struct Stream {
    Queues spec;
    Ref input, events, placed, begin, count, selected, rows, fold, last;
    std::vector<Ref> state;
    std::map<Ref, Queues::Field> fields;
};

// Represent each scalar equation by its operator and operand identities.
// Only exact commutative operations exchange operands. No sample values
// are used to identify a recurrence.
class Expressions {
    std::vector<LoopStep> terms{{Code::empty}};
    std::map<std::tuple<Code, Ref, Ref, int64_t>, Ref> names;
    Ref intern(Code op, Ref a, Ref b, int64_t value = 0) {
        auto [it, added] = names.emplace(std::tuple{op, a, b, value}, unsigned(terms.size()));
        if (added)
            terms.push_back({op, a, b, 0, value});
        return it->second;
    }

  public:
    Ref variable(Ref id) {
        return intern(Code::local, 0, 0, id);
    }
    Ref number(int64_t n) {
        return intern(Code::literal, 0, 0, n);
    }
    Ref binary(Code op, Ref a, Ref b) {
        require(a && b);
        if (op == Code::add || op == Code::mul || op == Code::minimum || op == Code::bit_or ||
            op == Code::equal || op == Code::ne)
            if (a > b)
                std::swap(a, b);
        return intern(op, a, b);
    }
    Ref add(Ref a, Ref b) {
        return binary(Code::add, a, b);
    }
    Ref sub(Ref a, Ref b) {
        return binary(Code::sub, a, b);
    }
    Ref mul(Ref a, Ref b) {
        return binary(Code::mul, a, b);
    }
    Ref eq(Ref a, Ref b) {
        return binary(Code::equal, a, b);
    }
    LoopStep operator[](Ref id) const {
        return terms.at(id);
    }
    Ref name(Ref id) const {
        auto x = terms.at(id);
        require(x.op == Code::local);
        return unsigned(x.value);
    }
};

enum class Phase { initial, exit, whole, part };
struct Trace {
    std::vector<Ref> values, entry;
    Ref loop = 0, stop = 0, done = 0, cursor = 0;
    std::set<Ref> changed;
    std::set<Ref> arithmetic;
    std::vector<Ref> roots;
    // Unused checked arithmetic is observable. All executed operations
    // must belong to a proven state transition or address calculation.
    void check(const Expressions& graph) const;
};
struct Service : Expressions {
    const std::vector<LoopStep>& code;
    Stream& in;
    Ref now, placed, quantity, ordered, ordinal;
    Ref zero, one;
    std::vector<Ref> skip;
    explicit Service(const std::vector<LoopStep>& steps, Stream& stream);
    Ref read(Trace& trace, Ref base, Ref at, unsigned kind);
    bool safe(Ref condition, Trace& trace);
    Trace run(unsigned event, Phase phase);
    void prove();
};
} // namespace hap::transform::loops::service

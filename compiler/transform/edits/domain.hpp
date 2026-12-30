#pragma once
#include "transform/equations.hpp"
#include "ir/ordered_edits.hpp"
#include <deque>
#include <set>

namespace hap::transform::edits {
using namespace equations;
using Test = Decision::Kind;
using Output = OrderedEdits::Output;

// Facts about values in the source program. A new vector version
// shares its predecessor. Materialize only the sparse edit sequence
// that must be visible to a guard or to the next iteration.
enum class Kind {
    argument,
    symbol,
    record,
    number,
    flag,
    verb,
    shape,
    raw,
    position,
    previous,
    row,
    load,
    buffer,
    lookup,
    delta,
    trace,
    byte,
    append,
    result,
    condition,
    length,
    remainder,
    low,
    division,
    high,
    planes,
    matrix,
    columns,
    digits,
    packed,
    image,
    offsets,
    lane,
    component,
    shifted
};
struct Fact;
using V = const Fact*;
using Fields = std::map<std::string, V, std::less<>>;
struct Fact {
    Kind kind;
    int64_t n = 0, d = 0;
    V parent = nullptr;
    Node source;
    Fields fields;
    Version version;
    Input input;
    V get(std::string_view key) const {
        auto p = fields.find(key);
        require(kind == Kind::record && p != fields.end());
        return p->second;
    }
};
inline bool is(V x, Kind k) {
    return x && x->kind == k;
}
inline bool number(V x, int64_t n) {
    return is(x, Kind::number) && x->n == n;
}
inline bool fits(int64_t x) {
    return x >= 0 && x <= 65535;
}

struct Question {
    Decision branch;
    bool periodic = false;
};
class Analysis {
    const ProgramGraph& graph;
    OrderedEdits plan;
    std::deque<Fact> facts;
    std::vector<Input> accessed;
    std::set<unsigned> indices;
    Fact *seed = nullptr, *trace = nullptr;
    std::vector<bool> path;
    std::vector<Version> packings;
    size_t cursor = 0;
    bool stepping = false, finished = false;
    unsigned budget = 0, attempts = 0, nesting = 0, peak = 0;

    Fact* make(Kind k, int64_t n = 0, int64_t d = 0, V parent = nullptr) {
        require(facts.size() < 8192);
        auto& next = facts.emplace_back();
        next.kind = k;
        next.n = n;
        next.d = d;
        next.parent = parent;
        return &next;
    }
    V argument(Input input);
    V lexical(Node value, V captures = nullptr);
    void check(Node pattern, V value, unsigned depth = 0) const;
    V call(V function, V left, V right);
    V body(const Scope&, V env, V left, V right);
    V instruction(Node n, V a, V b, V c);
    V field(Node op, V x);
    V literal(Node n);
    V arithmetic(std::string_view op, V x, V y);
    V predicate(std::string_view op, V x, V y);
    V select(V x, V y);
    V update(V index, V array, V value);
    V join(V x, V y);
    V layout(Node n, V x, V y);
    bool decide(V test);

    unsigned branch(Decision);
    void observe(V initial, V next, Decision& out, bool& found_words, bool& found_byte) const;
    unsigned explore(V step, V initial, V point);
    V fold(V initial, V range, V step);

  public:
    explicit Analysis(const ProgramGraph& g) : graph(g) {}
    std::optional<OrderedEdits> prove(const Scope&);
};
} // namespace hap::transform::edits

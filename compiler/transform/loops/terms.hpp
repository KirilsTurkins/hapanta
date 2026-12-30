#pragma once
#include "transform/analysis.hpp"
#include "transform/loops/queues.hpp"
#include <memory>

namespace hap::transform::loops {
// Symbolic values during compilation. Records, captures and index sets
// are resolved here. The emitted program has no dynamic field lookup in
// its loops and contains no function pointers to this compiler.
enum class Kind {
    input,
    scalar,
    ratio,
    record,
    symbol,
    verb,
    self,
    array,
    indices,
    gather,
    mapped,
    predicate,
    formula,
    initial,
    interval,
    digits,
    constants,
    grid,
    tiles,
    raster,
    text,
    stack,
    row,
    rows,
    report,
    bytes
};
struct Term;
using V = std::shared_ptr<Term>;
inline bool is(const V& x, Kind k);
struct Change {
    // Merged choices use one-based offsets with zero for a disabled
    // update. A single proven path can keep the index directly.
    Ref offset, value;
    bool operator==(const Change&) const = default;
};
struct Term {
    Kind kind;
    Type type = Type::integer;
    Ref ref = 0;
    Buffer data;
    Ref capacity = 0, begin = 0, upper = 0;
    unsigned stride = 1, offset = 0;
    bool private_vector = false;
    Ref merge = 0;
    std::vector<Change> pending;
    TableFormat format;
    std::vector<V> cells;
    Input input;
    Node source;
    V x, y, fn;
    std::map<std::string, V, std::less<>> fields;
    V field(std::string_view name) const {
        auto it = fields.find(name);
        require(kind == Kind::record && it != fields.end());
        return it->second;
    }
};
inline bool is(const V& x, Kind k) {
    return x && x->kind == k;
}
inline V term(Kind kind, Ref ref = 0, Type type = Type::integer) {
    auto x = std::make_shared<Term>();
    x->kind = kind;
    x->type = type;
    x->ref = ref;
    return x;
}
inline V argument(Input input) {
    auto x = term(Kind::input);
    x->input = std::move(input);
    return x;
}
inline V array(Buffer data) {
    auto x = term(Kind::array, data.size, data.type);
    x->data = data;
    x->capacity = data.size;
    return x;
}
inline V scalar(Ref id, Type type = Type::integer) {
    return term(Kind::scalar, id, type);
}
inline bool vector(const V& x) {
    return is(x, Kind::indices) || is(x, Kind::array) || is(x, Kind::mapped) || is(x, Kind::gather);
}
struct Trace;
class Analysis {
    friend struct PathSearch;
    Trace* trace = nullptr;
    unsigned paths = 0;
    bool split_step(V fn, V state, V row);
    const ProgramGraph& graph;
    Builder emit;
    QueueProbe queues;
    unsigned depth = 0, steps = 0, loops = 0;
    unsigned bindings = 0, revisions = 0;
    Type input_type = Type::i32;
    std::vector<Input> accessed;
    V lexical(Node n, V env = {});
    Node bound_function(Node n);
    Buffer reserve(Type type, Ref capacity);
    V initial(Node n, V a, V b);
    V version(V x, Ref anchor, Ref rows);
    V update(V target, V index, V value);
    V extend(V target, V one);
    void reconcile(V x, V y, std::vector<std::pair<Ref, Ref>>& writes);
    V columns(Node n, V a, V b);
    V formula(V x, Ref i);
    V cast(Node n, V a, V b);
    void match(Node pattern, V value, unsigned depth = 0);
    V project(Node n, V value);
    V as_scalar(V x, Type fallback = Type::integer);
    V as_array(V x, Type fallback = Type::i32);
    V expect(Node pattern, V x, unsigned level = 0);
    V arithmetic(std::string_view op, V a, V b);
    V instruction(Node n, V a, V b, V c);
    V body(const Scope& scope, V env, V a, V b, V dest = {}, V function = {}, Node until = {});
    V invoke(V f, V a, V b, V dest = {});
    void publish(V value, std::string name = {});
    V storage(V x, Ref anchor = 0, Ref rows = 0);
    void transfer(V lhs, V rhs, V second = {}, V other = {});
    V reduce(V seed, V xs, V fn);
    V total(V xs);
    V element(V xs, Ref i);
    Ref checked(Type type, Ref value);
    V table(Node n, V a, V b, V c);
    V rows(V xs, V fn);
    V affine(std::string_view op, V a, V b);
    V project_indices(V x, V indices);
    V select_many(V x, V indices);
    V positions(V condition);
    V grouped(V xs, Ref key, unsigned keys);
    V point(V x, Ref i);
    V sequence(Node n, V a, V b, V c);
    V interval(V start, V stop);
    V slice(V input, Ref from, Ref to);
    V decode(V base, V cells);
    V tile(Node n, V a, V b, V c);
    V tile_map(V grid, V function);

  public:
    explicit Analysis(const ProgramGraph& g) : graph(g) {}
    LoopPlan prove(const Scope& root);
};
} // namespace hap::transform::loops

#include "transform/analysis.hpp"
#include "transform/loops/build.hpp"

namespace hap::transform::loops {
namespace {
using Kind = Aggregate::Kind;
Node cast(Node n, std::string_view type) {
    require(n.is("hp_field") && n.label() == "packed");
    auto op = pair(n[0], "hp_represent");
    require(dimensions(op[0], type) == 0);
    return op[1];
}
Node increment(Node n, int64_t k) {
    pair(n, "hp_add");
    if (n[0].integer() == k)
        return n[1];
    require(n[1].integer() == k);
    return n[0];
}
Node subtract(Node n, int64_t k) {
    pair(n, "hp_sub");
    require(n[1].integer() == k);
    return n[0];
}
bool singleton_zero(Node n) {
    auto& data = n.op().args[0].text;
    return n.is("hp_array_literal") && n.label() == "i32" && data.size() == 13 && data[0] == 1 &&
           data[1] == 1 && std::all_of(data.begin() + 2, data.end(), [](auto c) { return !c; });
}
LoopPlan shifts(const ProgramGraph& graph, const Scope& scope, Node n) {
    pair(n, "hp_select");
    auto index = n[1].integer();
    auto fold = n[0];
    auto fn = step_rule(fold);
    pure(fn, true);
    auto seed = pair(fold[0], "hp_repeat");
    require(singleton_zero(seed[1]));
    auto& literal = seed[0].op().args[0].text;
    require(literal.size() == 17);
    int64_t width;
    std::memcpy(&width, literal.data() + 9, 8);
    require(width >= 1 && width <= 65536 && flow::singleton(seed[0].op(), width) && index && *index >= 0 &&
            *index < width);
    auto count = formal(plain(fold[1], "hp_iota"), scope);
    auto& body = graph.callee(fn);
    auto update = pair(expression(body), "hp_max");
    auto state = body[2], i = body[3];
    require(update[0] == state);
    auto shifted = pair(update[1], "hp_join");
    auto zeros = pair(shifted[0], "hp_repeat");
    require(singleton_zero(zeros[1]));
    auto k = single(zeros[0]);
    auto at = pair(plain(k, "hp_widen"), "hp_select");
    require(at[1] == i);
    auto candidate = pair(shifted[1], "hp_add");
    auto value = pair(candidate[0], "hp_select");
    require(value[1] == i);
    auto shortened = pair(candidate[1], "hp_drop");
    auto back = pair(shortened[0], "hp_sub");
    require(shortened[1] == state && back[0].integer() == 0 && back[1] == k);
    Builder emit;
    auto weights = emit.array(formal(at[0], scope), Type::i32);
    auto values = emit.array(formal(value[0], scope), Type::i32);
    emit.same(emit.scalar(count), weights.size);
    emit.same(weights.size, values.size);
    auto cells = emit.space(Type::i32, unsigned(width));
    Aggregate q{Kind::shifts};
    q.width = unsigned(width);
    q.bias = unsigned(*index);
    emit.result(Type::i32, emit.observe(weights, q, values, cells));
    return emit.finish();
}

// Prove both the starting flags and the complete arithmetic progression
// of cleared positions. In particular crossing out p itself, skipping a
// multiple, or starting the progression at another value is observable.
LoopPlan multiples(const ProgramGraph& graph, const Scope& scope, Node n) {
    auto fold = plain(plain(n, "hp_length"), "hp_where");
    auto fn = step_rule(fold);
    pure(fn, true);
    auto flags = pair(fold[0], "hp_le");
    require(flags[0].integer() == 2);
    auto limit = increment(plain(flags[1], "hp_iota"), 1);
    auto high = subtract(plain(increment(fold[1], 2), "hp_iota"), 1);
    auto root = plain(plain(cast(high, "ℤ"), "hp_floor"), "hp_root");
    require(cast(root, "f64") == limit);
    auto& body = graph.callee(fn);
    auto [test, yes, no] = choice(body);
    auto state = body[2], p = body[3];
    auto at = pair(plain(test, "hp_not"), "hp_select");
    require(yes == state && at[0] == state && at[1] == p);
    require(no.is("hp_update_at") && no[1] == state);
    auto positions = pair(no[0], "hp_mul");
    auto start = pair(positions[1], "hp_add");
    require(positions[0] == p && start[0] == p);
    auto difference = pair(increment(plain(start[1], "hp_iota"), 1), "hp_sub");
    auto ratio = pair(plain(difference[0], "hp_floor"), "hp_div");
    require(difference[1] == p && ratio[1] == p && ratio[0].resolve() == limit);
    auto map = no[2];
    require(map.is("hp_call") && !map[1]);
    auto selected = pair(map[2], "hp_select");
    require(selected[0] == state && selected[1] == positions);
    pure(map[0], false);
    auto& mapper = graph.callee(map[0]);
    auto clear = pair(expression(mapper), "hp_and");
    require(clear[0].is("hp_flag") && !clear[0].op().args[0].bits && clear[1] == mapper[3]);
    Builder emit;
    auto count = emit.scalar(formal(limit, scope));
    emit.check(emit.cmp(Code::ge, count, emit.constant(1)));
    auto data = emit.space(Type::u8, count, 1, 1);
    emit.result(Type::integer, emit.observe(data, {Kind::marks}));
    return emit.finish();
}
LoopPlan neighbors(const ProgramGraph& graph, const Scope& scope, Node n) {
    auto power = plain(n, "hp_fold_add");
    require(power.is("hp_iterate"));
    auto iterations = power[2].integer();
    require(iterations && *iterations > 0 && *iterations <= 64);
    auto fn = power[0];
    signature(fn, false, true, [](Node pattern, bool) { require(dimensions(pattern, "i32") == 1); });
    auto& body = graph.callee(fn);
    auto result = pair(expression(body), "hp_min");
    auto least = result[1];
    require(result[0] == body[3] && least.is("hp_fold_min") && !least[0] && least.label() == "1");
    auto added = pair(least[1], "hp_add");
    auto matrix = pair(added[1], "hp_reshape");
    auto positions = pair(matrix[1], "hp_select");
    auto sources = plain(matrix[0], "hp_shape");
    require(positions[0] == body[3] && plain(positions[1], "hp_ravel") == sources);
    Builder emit;
    auto keys = emit.matrix(formal(checked(sources.resolve(), "i32", 2), scope), Type::i32);
    auto costs = emit.matrix(formal(checked(added[0].resolve(), "i32", 2), scope), Type::i32);
    auto values = emit.array(formal(power[1], scope), Type::i32);
    auto work = emit.space(Type::i32, values.size, 2);
    Aggregate q{Kind::neighbors};
    q.width = unsigned(*iterations);
    emit.result(Type::i32, emit.observe(keys, q, costs, values, work));
    return emit.finish();
}
LoopPlan product(const Scope& scope, Node n) {
    auto dot = pair(plain(cast(n, "ℤ"), "hp_fold_add"), "hp_mul");
    Builder emit;
    auto a = emit.array(formal(checked(dot[0], "f64", 1), scope), Type::f64);
    auto b = emit.array(formal(checked(dot[1], "f64", 1), scope), Type::f64);
    emit.same(a.size, b.size);
    emit.result(Type::integer, emit.observe(a, {Kind::integral_product}, b));
    return emit.finish();
}
} // namespace
LoopPlan reductions(const ProgramGraph& graph, const Scope& scope, Node n) {
    if (n.is("hp_length"))
        return multiples(graph, scope, n);
    if (n.is("hp_fold_add"))
        return neighbors(graph, scope, n);
    if (n.is("hp_select"))
        return shifts(graph, scope, n);
    return product(scope, n);
}
} // namespace hap::transform::loops

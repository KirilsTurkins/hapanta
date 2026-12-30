#include "transform/loops/terms.hpp"

namespace hap::transform::loops {
namespace {
// A deferred producer must be fully consumed on this path. In
// particular, no guard may skip a potentially failing indexed read.
bool consumed_by_sum(Node n) {
    auto& code = n.scope->fn->code;
    auto i = &n.op() - code.data();
    require(size_t(i) + 1 < code.size());
    const auto& use = code[i + 1];
    return use.target == "hp_fold_add" && flow::value(use, 1) == n.id && !flow::value(use, 0) &&
           use.args[2].text.empty();
}
// The operation has to be the entire recurrence, including the stop
// test and the order of the remainder operands. Looking only at the
// last recursive call would silently discard other guarded results.
bool euclidean(const ProgramGraph& graph, V xs) {
    if (!is(xs, Kind::mapped) || !is(xs->fn, Kind::verb))
        return false;
    for (auto& x : {xs->x, xs->y})
        if (!is(x, Kind::array) || x->data.type != Type::i32 || x->type != Type::integer || x->x ||
            x->begin || x->ref != x->data.size || x->stride != 1 || x->offset)
            return false;
    auto rule = xs->fn->source;
    if (!rule.is("hp_rule_pp") && !rule.is("hp_rule_cc") && !rule.is("hp_rule_pc") && !rule.is("hp_rule_cp"))
        return false;
    try {
        signature(rule, true, true, [](Node pattern, bool) { require(dimensions(pattern, "ℤ") == 0); });
        auto& body = graph.callee(rule);
        auto [test, finish, step] = choice(body);
        auto x = body[2], y = body[3];
        pair(test, "hp_equal");
        if (!((test[0] == y && test[1].integer() == 0) || (test[1] == y && test[0].integer() == 0)))
            return false;
        return finish == x && step.is("hp_recur") && !step.op().args[4].bits && step[0].is("hp_self") &&
               step[1] == y && step[2].is("hp_residue") && step[2][0] == y && step[2][1] == x;
    } catch (const Decline&) {
        return false;
    }
}
} // namespace
V Analysis::element(V xs, Ref i) {
    if (is(xs, Kind::indices))
        return scalar(emit.add(emit.mul(i, emit.constant(xs->stride)), emit.constant(xs->offset)));
    if (is(xs, Kind::array))
        return point(xs, i);
    if (is(xs, Kind::gather)) {
        auto index = element(xs->y, i);
        return point(xs->x, index->ref);
    }
    require(is(xs, Kind::mapped));
    auto left = xs->x ? element(xs->x, i) : V{};
    auto right = element(xs->y, i);
    return as_scalar(invoke(xs->fn, left, right));
}
V Analysis::total(V xs) {
    require(is(xs, Kind::mapped) || is(xs, Kind::gather));
    if (euclidean(graph, xs)) {
        ++loops;
        return scalar(emit.gcd_sum(xs->x->data, xs->y->data));
    }
    auto result = emit.local(emit.constant(0));
    auto i = emit.range(xs->ref);
    auto value = element(xs, i);
    require(value->type != Type::flag);
    emit.assign(result, checked(value->type, emit.add(result, value->ref)));
    emit.next();
    ++loops;
    return scalar(result, value->type);
}
V Analysis::reduce(V seed, V xs, V fn) {
    require(seed && (is(xs, Kind::indices) || is(xs, Kind::array)));
    // Keep dense fixed-word scans with the vector recurrence pass.
    require(is(xs, Kind::indices) || is(seed, Kind::record));
    auto start = emit.position();
    bool selected =
        queues.selected && !queues.fold && queues.group(*xs) && emit.immutable(queues.selection_end);
    auto state = storage(seed, 0, xs->ref);
    auto i = emit.range(xs->ref);
    auto row = element(xs, i);
    if (!revisions || selected || !split_step(fn, state, row))
        invoke(fn, state, row, state);
    emit.next();
    if (selected) {
        queues.seeds = start;
        queues.fold = i;
        queues.last = emit.position() - 1;
    }
    ++loops;
    return state;
}
V Analysis::sequence(Node n, V a, V b, V c) {
    auto& op = n.op().target;
    if (op == "hp_length" && !a)
        return scalar(as_array(b, input_type)->ref);
    if (op == "hp_iota" && !a) {
        auto count = as_scalar(b);
        require(count->type == Type::integer);
        emit.check(emit.cmp(Code::ge, count->ref, emit.constant(0)));
        return term(Kind::indices, count->ref);
    }
    if (op == "hp_range" && n.label().empty())
        return interval(a, b);
    if ((op == "hp_take" || op == "hp_drop") && n.label().empty()) {
        auto k = as_scalar(a);
        require(k->type == Type::integer);
        auto input = as_array(b, input_type);
        return op == "hp_take" ? slice(input, emit.constant(0), k->ref) : slice(input, k->ref, input->ref);
    }
    if (op == "hp_sub" && is(a, Kind::array) && a->type == Type::u8 && is(b, Kind::scalar) &&
        b->type == Type::u8 && n.label().empty()) {
        auto next = &n.op() + 1;
        const auto limit = n.scope->fn->code.data() + n.scope->fn->code.size();
        while (next < limit && next->target == "hp_number")
            ++next;
        require(next < limit && next->target == "hp_decode" && flow::value(*next, 1) == n.id);
        auto digits = term(Kind::digits, a->ref);
        digits->x = a;
        digits->y = b;
        return digits;
    }
    if (op == "hp_decode" && n.label().empty())
        return decode(a, b);
    if (op == "hp_select" && n.label().empty()) {
        a = as_array(a, input_type);
        if (is(b, Kind::interval))
            return slice(a, b->begin, b->ref);
        if (is(b, Kind::indices))
            return project_indices(a, b);
        if (is(b, Kind::array)) {
            require(b->type != Type::flag);
            if (!consumed_by_sum(n))
                return select_many(a, b);
            auto view = term(Kind::gather, b->ref, a->type);
            view->x = a;
            view->y = b;
            return view;
        }
        auto i = as_scalar(b);
        require(i->type != Type::flag);
        return point(a, i->ref);
    }
    if ((op == "hp_mul" || op == "hp_add") && (is(a, Kind::indices) || is(b, Kind::indices)))
        return affine(op, a, b);
    if ((op == "hp_equal" || op == "hp_ne") && (is(a, Kind::array) || is(b, Kind::array))) {
        if (is(b, Kind::array))
            std::swap(a, b);
        require(is(a, Kind::array));
        auto pred = term(Kind::predicate, a->ref, Type::flag);
        pred->x = a;
        pred->y = as_scalar(b, a->type);
        require(pred->y->type == a->type);
        pred->source = n;
        return pred;
    }
    if (op == "hp_where" && !a)
        return positions(b);
    if (op == "hp_iterate") {
        auto count = as_scalar(c);
        require(count->type == Type::integer);
        auto state = storage(b);
        emit.range(count->ref);
        invoke(a, {}, state, state);
        emit.next();
        ++loops;
        return state;
    }
    if (op == "hp_fold") {
        require(is(c, Kind::record) && c->fields.size() == 1);
        if (is(b, Kind::input))
            b = as_array(b);
        return reduce(a, b, c->field("verb"));
    }
    if (op == "hp_each") {
        const bool direct = &n.op() + 2 == n.scope->fn->code.data() + n.scope->fn->code.size() &&
                            n.scope->fn->code.back().action == Action::finish &&
                            flow::value(n.scope->fn->code.back(), 0) == n.id;
        if (!a && !consumed_by_sum(n) && !direct)
            return rows(b, c);
        require(direct || consumed_by_sum(n));
        if (is(b, Kind::input))
            b = as_array(b);
        if (is(a, Kind::input))
            a = as_array(a);
        require((is(b, Kind::array) || is(b, Kind::indices)) &&
                (!a || is(a, Kind::array) || is(a, Kind::indices)));
        if (a)
            emit.same(a->ref, b->ref);
        // Empty maps ask the original rule for an element prototype.
        emit.check(emit.cmp(Code::gt, b->ref, emit.constant(0)));
        auto mapped = term(Kind::mapped, b->ref);
        mapped->x = a;
        mapped->y = b;
        mapped->fn = c;
        mapped->capacity = b->capacity ? b->capacity : b->ref;
        return mapped;
    }
    if (op == "hp_fold_add" && !a && n.label().empty())
        return total(b);
    return tile(n, a, b, c);
}
} // namespace hap::transform::loops

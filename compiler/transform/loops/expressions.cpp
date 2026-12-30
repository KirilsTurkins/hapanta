#include "transform/loops/terms.hpp"

namespace hap::transform::loops {
// Exact elementwise arithmetic defines a virtual column. Shape and
// divisor failures are observable even when a later selection is empty.
// The column can be read directly through an affine or indirect view.
V Analysis::columns(Node n, V a, V b) {
    require(n.label().empty());
    if (n.is("hp_floor")) {
        require(!a && is(b, Kind::ratio) && b->x);
        return b->x;
    }
    auto xs = is(a, Kind::array) ? a : b;
    auto other = xs == a ? b : a;
    require(is(xs, Kind::array) && xs->type == Type::integer && other &&
            (is(other, Kind::array) || is(other, Kind::scalar)) && other->type == Type::integer);
    if (is(other, Kind::array))
        emit.same(xs->ref, other->ref);
    if (n.is("hp_div")) {
        require(is(b, Kind::scalar));
        emit.check(emit.cmp(Code::gt, b->ref, emit.constant(0)));
    } else
        require(n.is("hp_mul") || n.is("hp_add") || n.is("hp_sub"));
    auto out = array(xs->data);
    out->type = Type::integer;
    out->ref = xs->ref;
    out->capacity = xs->capacity;
    out->fn = term(Kind::formula);
    out->fn->source = n;
    out->x = a;
    out->y = b;
    if (n.is("hp_div")) {
        auto ratio = term(Kind::ratio);
        ratio->x = out;
        return ratio;
    }
    return out;
}
V Analysis::formula(V x, Ref i) {
    require(is(x->fn, Kind::formula) && ++steps < 16000);
    auto item = [&](V v) { return is(v, Kind::array) ? point(v, i) : v; };
    auto a = item(x->x), b = item(x->y);
    auto result = arithmetic(x->fn->source.op().target, a, b);
    if (is(result, Kind::ratio))
        return scalar(result->ref);
    return result;
}
V Analysis::cast(Node n, V a, V b) {
    require(is(a, Kind::symbol) && a->source.is("hp_form") && is(b, Kind::array) && b->type == Type::integer);
    auto name = a->source.op().args[0].text;
    require(name == "i32" || name == "i64" || name == "u8");
    auto type = name == "i32" ? Type::i32 : name == "i64" ? Type::i64 : Type::u8;
    require(n.label().empty());
    auto data = reserve(type, b->capacity);
    auto i = emit.range(b->ref);
    emit.write(data, i, checked(type, point(b, i)->ref));
    emit.next();
    ++loops;
    auto values = array(data);
    values->capacity = b->capacity;
    values->ref = b->ref;
    auto packed = term(Kind::record);
    packed->fields.emplace("packed", values);
    return packed;
}
} // namespace hap::transform::loops

#include "transform/loops/terms.hpp"

namespace hap::transform::loops {
V Analysis::interval(V start, V stop) {
    auto first = as_scalar(start), last = as_scalar(stop);
    require(first->type == Type::integer && last->type == Type::integer);
    auto bounds = term(Kind::interval, last->ref);
    bounds->begin = first->ref;
    // Even an unused range can fail. Limit virtual ranges to extents
    // representable by the checked array path.
    auto distance = emit.sub(last->ref, first->ref);
    emit.check(emit.cmp(Code::ge, distance, emit.constant(0)));
    emit.check(emit.cmp(Code::le, distance, emit.constant(INT32_MAX)));
    return bounds;
}
V Analysis::slice(V input, Ref from, Ref to) {
    require(is(input, Kind::array) && !input->x && input->stride == 1 && !input->offset);
    emit.check(emit.cmp(Code::ge, from, emit.constant(0)));
    emit.check(emit.cmp(Code::ge, to, from));
    emit.check(emit.cmp(Code::le, to, input->ref));
    auto out = std::make_shared<Term>(*input);
    out->begin = input->begin ? emit.add(input->begin, from) : from;
    out->ref = emit.sub(to, from);
    auto upper = emit[to];
    // A window of fixed width needs only that many delimiter slots,
    // even when it begins deep inside a much larger dynamic buffer.
    if (upper.op == Code::add && upper.a == from && emit.literal(upper.b)) {
        auto n = emit[upper.b].value;
        if (n >= 0 && n <= 65536)
            out->capacity = upper.b;
    }
    if (upper.op == Code::literal && upper.value >= 0 && upper.value <= 65536)
        out->capacity = to;
    return out;
}
V Analysis::decode(V base, V cells) {
    require(is(base, Kind::scalar) && base->type == Type::integer && emit.literal(base->ref));
    auto radix = emit[base->ref].value;
    require(radix >= 2 && radix <= 256);
    auto source = is(cells, Kind::digits) ? cells->x : cells;
    require(is(source, Kind::array) && source->type == Type::u8);
    auto value = emit.local(emit.constant(0));
    emit.check(source->ref);
    auto i = emit.range(source->ref);
    auto digit = point(source, i)->ref;
    if (is(cells, Kind::digits))
        digit = emit.unary(Code::narrow8, emit.sub(digit, cells->y->ref));
    emit.check(emit.cmp(Code::lt, digit, base->ref));
    emit.assign(value, emit.add(emit.mul(value, base->ref), digit));
    emit.next();
    ++loops;
    return scalar(emit.snapshot(value));
}
} // namespace hap::transform::loops

#include "transform/loops/trace.hpp"

namespace hap::transform::loops {
void Analysis::match(Node pattern, V value, unsigned level) {
    require(value && level <= 16);
    pattern = pattern.resolve();
    if (pattern.is("hp_any"))
        return;
    require(is(value, Kind::record));
    auto p = pattern;
    unsigned count = 0;
    for (; p; p = p[0]) {
        require(p.is("hp_with"));
        match(p[1], value->field(p.label()), level + 1);
        ++count;
    }
    require(count == value->fields.size());
}

// An allocation is bounded by an input extent, never by a loop-local
// pointer or the host's available free memory. Unused suffixes and
// partial rows can make the live prefix smaller than this reservation.
Buffer Analysis::reserve(Type type, Ref capacity) {
    auto d = emit[capacity];
    if (d.op == Code::literal) {
        require(d.value >= 0 && d.value <= 65536);
        return emit.space(type, unsigned(d.value));
    }
    unsigned divisor = 1;
    if (d.op == Code::quotient) {
        auto den = emit[d.b];
        require(den.op == Code::literal && den.value > 0 && den.value <= 65536);
        divisor = unsigned(den.value);
        capacity = d.a;
        d = emit[capacity];
    }
    while (d.op == Code::sub && emit.literal(d.b) && emit[d.b].value >= 0) {
        capacity = d.a;
        d = emit[capacity];
    }
    return emit.space(type, capacity, 1, 0, divisor);
}
V Analysis::initial(Node n, V a, V b) {
    if (n.is("hp_text")) {
        require(n.op().args[1].bits == 2 && n.op().args[0].text.empty());
        auto x = term(Kind::initial, emit.constant(0), Type::u8);
        x->x = scalar(emit.constant(0), Type::u8);
        return x;
    }
    if (n.is("hp_array_literal")) {
        auto& raw = n.op().args[0].text;
        require(raw.size() >= 10 && raw.size() <= 73 && raw[0] == 1);
        uint64_t count;
        std::memcpy(&count, raw.data() + 1, 8);
        require(count <= 64 && raw.size() == 9 + count);
        auto literals = term(Kind::constants, 0, Type::u8);
        for (unsigned j = 0; j < count; ++j)
            literals->cells.push_back(scalar(emit.constant(uint8_t(raw[9 + j])), Type::u8));
        return literals;
    }
    require(n.is("hp_repeat") && n.label().empty());
    auto one = [](V xs) {
        require((is(xs, Kind::stack) || is(xs, Kind::constants)) && xs->cells.size() == 1);
        return xs->cells.front();
    };
    auto count = one(a), value = one(b);
    require(count->type == Type::integer && is(value, Kind::scalar));
    emit.check(emit.cmp(Code::ge, count->ref, emit.constant(0)));
    emit.check(emit.cmp(Code::le, count->ref, emit.constant(INT32_MAX)));
    auto x = term(Kind::initial, count->ref, value->type);
    x->x = value;
    return x;
}
V Analysis::version(V x, Ref anchor, Ref rows) {
    if (anchor) {
        // A branch joins arrays by joining ordered offsets and values.
        // Never install a speculative write in a preceding version.
        require(is(x, Kind::array) && x->private_vector);
        auto y = array(x->data);
        y->capacity = x->capacity;
        y->private_vector = true;
        y->merge = anchor;
        y->ref = emit.merge(anchor);
        return y;
    }
    require(rows && emit.outside() && !x->private_vector);
    bool init = is(x, Kind::initial);
    auto capacity = init ? x->ref : x->capacity;
    if (init && emit.literal(capacity) && emit[capacity].value == 0)
        capacity = rows;
    auto data = reserve(x->type, capacity);
    emit.check(emit.cmp(Code::le, x->ref, data.size));
    if (!init || !emit.literal(x->x->ref) || emit[x->x->ref].value != 0) {
        auto i = emit.range(x->ref);
        auto item = init ? x->x : point(x, i);
        emit.write(data, i, item->ref);
        emit.next();
    }
    auto y = array(data);
    y->ref = emit.local(x->ref);
    y->private_vector = true;
    y->capacity = capacity;
    ++revisions;
    return y;
}
V Analysis::update(V target, V index, V value) {
    require(is(target, Kind::array) && target->private_vector && target->type == target->data.type &&
            !target->x && !target->begin && !target->offset && target->stride == 1 &&
            target->pending.size() < 32);
    auto i = as_scalar(index);
    value = as_scalar(value, target->type);
    require(i->type == Type::integer && value->type == target->type);
    emit.check(emit.cmp(Code::ge, i->ref, emit.constant(0)));
    emit.check(emit.cmp(Code::lt, i->ref, target->ref));
    auto next = std::make_shared<Term>(*target);
    auto offset = trace ? emit.snapshot(i->ref) : emit.add(i->ref, emit.constant(1));
    next->pending.push_back({offset, emit.snapshot(value->ref)});
    return next;
}
V Analysis::extend(V target, V one) {
    require(target->private_vector && !target->x && !target->begin && !target->offset &&
            target->stride == 1 && (is(one, Kind::stack) || is(one, Kind::constants)) &&
            one->cells.size() == 1);
    auto more = std::make_shared<Term>(*target);
    more->ref = emit.add(target->ref, emit.constant(1));
    emit.check(emit.cmp(Code::le, more->ref, target->data.size));
    return update(more, scalar(target->ref), one->cells.front());
}
void Analysis::reconcile(V dst, V src, std::vector<std::pair<Ref, Ref>>& writes) {
    require(is(src, Kind::array) && src->private_vector && dst->private_vector && src->data == dst->data &&
            dst->type == src->type && src->type == src->data.type && !src->x && !src->begin && !src->offset &&
            src->stride == 1);
    if (dst->ref != src->ref)
        writes.emplace_back(dst->ref, src->ref);
    if (trace) {
        require(!dst->merge);
        trace->install(emit, *src, true);
    } else if (dst->merge) {
        // Slots are zeroed before this choice, so a shorter arm needs
        // no special case. A later update may alias an earlier one.
        for (size_t i = 0; i < src->pending.size(); ++i) {
            if (i == dst->pending.size())
                dst->pending.push_back({emit.merge(dst->merge), emit.merge(dst->merge)});
            auto& target = dst->pending[i];
            auto& candidate = src->pending[i];
            writes.emplace_back(target.offset, candidate.offset);
            writes.emplace_back(target.value, candidate.value);
        }
    } else {
        // Only a fold's back edge can commit a version, and every
        // component of the result has already been evaluated.
        for (auto& change : src->pending) {
            emit.when(change.offset);
            emit.write(dst->data, emit.sub(change.offset, emit.constant(1)), change.value);
            emit.end();
        }
    }
}
} // namespace hap::transform::loops

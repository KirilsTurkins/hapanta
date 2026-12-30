#include "transform/loops/trace.hpp"

namespace hap::transform::loops {
// A regular selection of widened elements can keep its original byte
// storage. Validate the entire selection, including elements the
// consumer might later discard.
V Analysis::affine(std::string_view op, V a, V b) {
    if (is(b, Kind::indices))
        std::swap(a, b);
    require(is(a, Kind::indices) && is(b, Kind::scalar) && b->type == Type::integer && emit.literal(b->ref));
    auto factor = emit[b->ref].value;
    require(factor >= 0 && factor <= INT32_MAX);
    auto result = std::make_shared<Term>(*a);
    uint64_t stride = a->stride, offset = a->offset;
    if (op == "hp_add")
        offset += factor;
    else if (op == "hp_mul") {
        stride *= factor;
        offset *= factor;
    } else
        throw Decline{};
    require(stride > 0 && stride <= INT32_MAX && offset <= INT32_MAX);
    result->stride = unsigned(stride);
    result->offset = unsigned(offset);
    return result;
}
V Analysis::project_indices(V x, V indices) {
    require(is(x, Kind::array) && is(indices, Kind::indices) && !x->x && !x->private_vector);
    auto out = std::make_shared<Term>(*x);
    auto n = indices->ref;
    emit.when(emit.cmp(Code::ne, n, emit.constant(0)));
    auto last = element(indices, emit.sub(n, emit.constant(1)));
    emit.check(emit.cmp(Code::lt, last->ref, x->ref));
    emit.end();
    auto stride = uint64_t(x->stride) * indices->stride;
    auto offset = x->offset + uint64_t(x->stride) * indices->offset;
    require(stride <= INT32_MAX && offset <= INT32_MAX);
    out->stride = unsigned(stride);
    out->offset = unsigned(offset);
    out->ref = n;
    return out;
}
V Analysis::point(V x, Ref i) {
    require(is(x, Kind::array));
    if (x->fn)
        return formula(x, i);
    if (x->x)
        return point(x->x, point(x->y, i)->ref);
    if (x->ref != x->data.size && !(emit[i].op == Code::range && emit[i].a == x->ref)) {
        emit.check(emit.cmp(Code::ge, i, emit.constant(0)));
        emit.check(emit.cmp(Code::lt, i, x->ref));
    }
    auto at = emit.add(emit.mul(i, emit.constant(x->stride)), emit.constant(x->offset));
    if (x->begin)
        at = emit.add(at, x->begin);
    if (trace && x->private_vector) {
        trace->install(emit, *x, false);
        return scalar(emit.read(x->data, at), x->type);
    }
    auto v = emit.read(x->data, at);
    for (auto& change : x->pending) {
        auto same = emit.cmp(Code::equal, change.offset, emit.add(at, emit.constant(1)));
        v = emit.choose(same, change.value, v);
    }
    return scalar(v, x->type);
}
V Analysis::select_many(V x, V indices) {
    require(is(x, Kind::array) && is(indices, Kind::array) && indices->type != Type::flag);
    // A list produced by where carries its source bound. A subsequent
    // projection can read the original data directly when that bound
    // covers every element. Attach the indirection to the consumer.
    if (indices->upper) {
        if (indices->upper != x->ref)
            emit.check(emit.cmp(Code::le, indices->upper, x->ref));
        auto out = array(x->data);
        out->x = x;
        out->y = indices;
        out->capacity = indices->capacity;
        out->type = x->type;
        out->ref = indices->ref;
        out->upper = x->upper;
        return out;
    }
    auto data = reserve(x->type, indices->capacity);
    auto i = emit.range(indices->ref);
    auto at = point(indices, i);
    emit.write(data, i, point(x, at->ref)->ref);
    emit.next();
    ++loops;
    auto out = array(data);
    out->type = x->type;
    out->ref = indices->ref;
    out->capacity = indices->capacity;
    return out;
}

// Scan the key column twice for the entire map. Prefix counts give the
// end of each group. Filling the index array backwards leaves the start
// of each group in the same counters and keeps source order stable.
// The following folds can rely on the original indices as timestamps.
V Analysis::grouped(V xs, Ref key, unsigned keys) {
    bool first = emit.immutable(key + 1);
    auto start = emit.start_prelude();
    const bool bytes = xs->data.type == Type::u8;
    auto bins = bytes ? std::max(256u, keys) : keys;
    auto counters = emit.space(Type::i32, bins + 1);
    auto data = emit.space(Type::i32, xs->capacity, 1);
    auto one = emit.constant(1);
    auto n = xs->ref;
    auto enter = [&](Ref k) {
        if (!bytes) {
            auto lo = emit.cmp(Code::ge, k, emit.constant(0));
            auto hi = emit.cmp(Code::lt, k, emit.constant(keys));
            emit.when(emit.binary(Code::bit_and, lo, hi));
        }
    };
    auto close = [&] {
        if (!bytes)
            emit.end();
    };
    auto i = emit.range(n);
    auto k = point(xs, i)->ref;
    enter(k);
    emit.write(counters, k, emit.add(emit.read(counters, k), one));
    close();
    emit.next();
    auto total = emit.local(emit.constant(0));
    auto j = emit.range(emit.constant(bins));
    emit.assign(total, emit.add(total, emit.read(counters, j)));
    emit.write(counters, j, total);
    emit.next();
    emit.write(counters, emit.constant(bins), total);
    auto last = emit.sub(n, one);
    auto step = emit.range(n);
    auto row = emit.sub(last, step);
    auto field = point(xs, row)->ref;
    enter(field);
    auto place = emit.sub(emit.read(counters, field), one);
    emit.write(counters, field, place);
    emit.write(data, place, row);
    close();
    emit.next();
    emit.before(key, start);
    loops += 3;
    auto out = array(data);
    out->begin = emit.read(counters, key);
    out->ref = emit.sub(emit.read(counters, emit.add(key, one)), out->begin);
    out->type = Type::integer;
    out->capacity = xs->capacity;
    out->upper = xs->ref;
    if (first && bytes && !xs->fn && !xs->private_vector && !xs->x && !xs->begin &&
        xs->type == Type::integer && xs->stride <= 4096 && xs->offset < xs->stride && queues.key == 0) {
        queues.spec.groups = keys;
        queues.spec.stride = xs->stride;
        queues.spec.group = xs->offset;
        queues.input = xs->data;
        queues.rows = n;
        queues.counters = counters;
        queues.indices = data;
        queues.histogram = i;
        queues.key = key;
        queues.begin = out->begin;
        queues.count = out->ref;
        queues.grouped_end = emit.position();
    }
    return out;
}

// A selection or map that escapes the equation needs its logical
// extent and element kind. Materialize strided or widened views from
// their selected coordinates only after all item checks have succeeded.
void Analysis::publish(V value, std::string name) {
    if (is(value, Kind::record)) {
        require(!name.empty() && emit.parents.size() < 16 && !value->fields.empty());
        emit.parents.push_back(std::move(name));
        for (auto& [key, field] : value->fields)
            publish(field, key);
        emit.parents.pop_back();
        return;
    }
    if (!vector(value)) {
        auto item = as_scalar(value);
        emit.result(item->type, item->ref, std::move(name));
        return;
    }
    const bool contiguous = is(value, Kind::array) && value->pending.empty() &&
                            value->type == value->data.type && !value->x && !value->offset &&
                            value->stride == 1;
    if (contiguous && !value->begin && emit[value->data.base].value >= loop::port_limit) {
        emit.vector_result(value->data, value->ref, std::move(name));
        return;
    }
    auto capacity = value->capacity ? value->capacity : value->ref;
    auto i = emit.range(value->ref);
    auto item = element(value, i);
    Buffer data;
    if (emit.literal(capacity)) {
        auto n = emit[capacity].value;
        require(n >= 0 && n <= 65536);
        data = emit.space(item->type, unsigned(n));
    } else
        data = emit.space(item->type, capacity, 1);
    emit.write(data, i, item->ref);
    emit.next();
    // A copy of a contiguous byte window is not a reason to select a
    // loop. The word entry can instead return a checked view of the
    // original input. Keep the copy alongside any real kernel work.
    const bool window = contiguous && value->begin && value->type == Type::u8 &&
                        emit[value->data.base].value < loop::port_limit;
    if (!window)
        ++loops;
    emit.vector_result(data, value->ref, std::move(name));
}

V Analysis::positions(V condition) {
    require(is(condition, Kind::predicate));
    auto xs = condition->x;
    auto key = condition->y->ref;
    if (condition->source.is("hp_equal") && emit[key].op == Code::range && !xs->x && !xs->begin &&
        xs->ref < key && emit[xs->ref].op != Code::local && emit[xs->data.base].value < loop::port_limit &&
        emit.outermost(key)) {
        auto n = emit[emit[key].a];
        if (n.op == Code::literal && n.value >= 2 && n.value <= 1024)
            return grouped(xs, key, unsigned(n.value));
    }
    bool selection = queues.key && !queues.selected && condition->source.is("hp_equal") &&
                     queues.candidates(emit, *xs) && emit.literal(key) && emit[key].value >= 0 &&
                     emit[key].value <= 255;
    auto data = reserve(Type::i32, xs->capacity);
    auto count = emit.local(emit.constant(0));
    auto i = emit.range(xs->ref);
    auto item = point(xs, i);
    V test;
    if (condition->source.is("hp_member")) {
        test = scalar(emit.constant(0), Type::flag);
        for (auto& k : condition->y->cells)
            test = arithmetic("hp_or", test, arithmetic("hp_equal", item, k));
    } else
        test = arithmetic(condition->source.op().target, item, condition->y);
    require(test->type == Type::flag);
    emit.when(test->ref);
    emit.write(data, count, i);
    emit.assign(count, emit.add(count, emit.constant(1)));
    emit.end();
    emit.next();
    ++loops;
    auto out = array(data);
    out->type = Type::integer;
    out->upper = xs->ref;
    out->ref = emit.snapshot(count);
    out->capacity = xs->capacity;
    if (selection) {
        queues.spec.push = unsigned(emit[key].value);
        queues.spec.kind = xs->x->offset;
        queues.positions = data;
        queues.selected = out->ref;
        queues.selection_end = emit.position();
    }
    return out;
}
} // namespace hap::transform::loops

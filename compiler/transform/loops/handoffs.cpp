#include "transform/loops/composition.hpp"

namespace hap::transform::loops::composition {
Bound Bound::plus(Bound y) const {
    if (!source)
        return {y.source, y.scale, y.extra + extra, y.divisor};
    if (!y.source)
        return {source, scale, extra + y.extra, divisor};
    require(source == y.source);
    return {source, scale + y.scale, extra + y.extra, std::min(divisor, y.divisor)};
}
// For n = q*d + r, r < d. Bound only the allocation by replacing r
// with d-1. The next stage still uses the exact prefix length.
Bound Bound::times(const Space& shape) const {
    auto d = shape.divisor;
    require(scale <= 255 && extra <= UINT32_MAX && divisor <= UINT32_MAX);
    return {source, scale * shape.scale, ((scale * (d - 1) + extra) / d) * shape.scale + shape.constant,
            divisor * d};
}
Buffer Bound::allocate(Builder& emit, Type type) const {
    require(extra <= loop::fuel && scale <= 255 && divisor && divisor <= UINT32_MAX);
    if (!scale)
        return emit.space(type, unsigned(extra));
    return emit.space(type, source, unsigned(scale), unsigned(extra), unsigned(divisor));
}

void Value::append(const Value& x) {
    require(x.type == Type::u8);
    if (x.kind == Kind::vector)
        pieces.push_back({x.data, x.ref});
    else {
        require(x.kind == Kind::pieces);
        pieces.insert(pieces.end(), x.pieces.begin(), x.pieces.end());
    }
    require(pieces.size() <= 64);
    capacity = capacity.plus(x.capacity);
}

// A rope exists only in the proof. Joining and asking for lengths
// needs no copies. Materialize a contiguous argument at its first
// consumer, using a single checked write of each component.
Item Chain::combine(Item x) {
    require(x->kind == Kind::pieces);
    auto dest = x->capacity.allocate(emit, Type::u8);
    auto zero = emit.constant(0), pos = zero;
    for (auto& part : x->pieces) {
        if (part.data.base)
            pos = emit.span({ByteSpan::Kind::copy}, part.data, dest, zero, part.count, pos);
        else if (part.fill)
            pos = emit.span({ByteSpan::Kind::fill}, {}, dest, pos, part.count, part.fill);
        else if (!part.literal.empty())
            pos = emit.span({ByteSpan::Kind::literal, loop::port_limit, loop::port_limit, part.literal}, {},
                            dest, pos);
    }
    emit.same(x->ref, pos);
    *x = *vector(dest, pos, x->capacity);
    return x;
}

// A byte consumer can take the formatted rows without ever making
// a text value. Each machine integer needs at most 20 bytes including its sign.
Item Chain::render(const TableFormat& format, const Item& cells, Ref count) {
    require(format.bytes && emit.literal(count) && cells->type == Type::integer);
    auto rows = emit[count].value;
    require(rows >= 0 && rows <= 65536 && format.columns <= 32);
    auto stride = format.columns * (20 + format.separator.size()) + format.between.size();
    auto capacity = Bound::fixed(format.prefix.size() + format.suffix.size() + uint64_t(rows) * stride);
    auto bytes = capacity.allocate(emit, Type::u8);
    auto length = emit.local(emit.constant(0));
    auto literal = [&](const std::string& part) {
        if (!part.empty()) {
            ByteSpan op{ByteSpan::Kind::literal};
            op.text = part;
            emit.assign(length, emit.span(std::move(op), {}, bytes, length));
        }
    };
    literal(format.prefix);
    auto i = emit.range(count);
    if (!format.between.empty()) {
        emit.when(i);
        literal(format.between);
        emit.end();
    }
    auto row = emit.mul(i, emit.constant(format.columns));
    for (unsigned j = 0; j < format.columns; ++j) {
        if (j)
            literal(format.separator);
        auto index = emit.add(row, emit.constant(j));
        auto n = emit.read(cells->data, index);
        emit.assign(length, emit.span({ByteSpan::Kind::decimal}, {}, bytes, length, n));
    }
    emit.next();
    literal(format.suffix);
    return vector(bytes, emit.snapshot(length), capacity);
}
} // namespace hap::transform::loops::composition

#include "core/slice.hpp"

namespace hap::rt {
V borrow_utf8(const V& x) {
    if (x.form && x.kind == Kind::text && x.scalar())
        return form(Kind::u8, vector_shape(unknown));
    // Strings are already encoded. The immutable owner retains even
    // short strings whose bytes live inside the original string object.
    const auto& s = string(x);
    if (s.empty())
        return byte_vector({});
    return stored(Kind::u8, BufferSlice{x.payload, 0}, vector_shape(s.size()));
}
HAP_ENTRY P hp_borrow_utf8(P, P b, P, Site site) {
    return result(site, [&] { return borrow_utf8(*b); });
}

V borrow_slice(const V& x, size_t lo, size_t hi) {
    if (x.scalar() || x.form || !slice_type(x.kind) || lo > hi || hi > x.shape[0].length)
        throw std::logic_error("invalid contiguous slice");
    const auto length = x.shape[0].length;
    if (!lo && hi == length)
        return x;
    auto shape = x.shape;
    shape[0] = {shape[0].name, hi - lo, {}};
    if (lo == hi || !x.size())
        return allocate(form(x.kind), shape);
    const auto stride = x.size() / length;
    auto origin = borrowed(x);
    BufferSlice slice{origin ? origin->owner : x.payload, (origin ? origin->first : 0) + lo * stride};
    if (x.kind == Kind::i32)
        if (auto window = slice.owner->window_i32(slice.first, (hi - lo) * stride))
            slice = {std::move(window), 0};
    return stored(x.kind, std::move(slice), std::move(shape));
}

V materialize(const V& x) {
    const auto* part = borrowed(x);
    if (!part)
        return x;
    if (x.kind == Kind::i32)
        return stored(Kind::i32, part->owner->copy_i32(part->first, x.size()), x.shape);
    if (x.kind == Kind::u8) {
        const auto src = elements<uint8_t>(x);
        return stored(Kind::u8, Bytes(src.begin(), src.end()), x.shape);
    }
    return std::visit(
        [&](const auto& items) -> V {
            if constexpr (requires { items.data(); }) {
                using Buffer = std::decay_t<decltype(items)>;
                auto start = items.data() + part->first;
                return stored(x.kind, Buffer(start, start + x.size()), x.shape);
            } else
                throw std::logic_error("invalid slice storage");
        },
        part->owner->contents());
}
V slice_item(const V& x, size_t index) {
    const auto* part = borrowed(x);
    if (!part)
        return cell(x, index);
    if (index >= x.size())
        throw std::out_of_range("element index out of bounds");
    if (x.kind == Kind::u8)
        return stored(Kind::u8, Bytes{elements<uint8_t>(x)[index]});
    if (x.kind == Kind::i32)
        return stored(Kind::i32, Ints{part->owner->i32_at(part->first + index)});
    auto result = allocate(form(x.kind), {});
    V owner{x.kind, vector_shape(part->first + x.size()), false, part->owner};
    assign(result, 0, owner, part->first + index);
    return result;
}
const void* input_data(const V& x) {
    const auto* part = borrowed(x);
    if (part && x.kind == Kind::u8)
        return elements<uint8_t>(x).data();
    const auto& base = part ? part->owner : x.payload;
    return std::visit(
        [&](const auto& items) -> const void* {
            if constexpr (requires { items.data(); })
                return part ? items.data() + part->first : items.data();
            else
                throw std::logic_error("invalid kernel input");
        },
        base->contents());
}
} // namespace hap::rt

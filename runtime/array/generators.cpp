#include "array/array.hpp"

#include <algorithm>
#include <type_traits>

namespace hap::rt {
namespace {
// A constant each returns exactly the captured cell. Build one cell,
// then copy complete runs using the destination's representation.
V fill(const V& value, const Shape& frame, bool query) {
    if (frame.empty())
        return value;
    auto type = describe_value(value);
    type.shape = append(frame, type.shape);
    if (query)
        return type;
    if (!volume(frame) &&
        std::any_of(type.shape.begin(), type.shape.end(), [](auto& d) { return d.length == unknown; }))
        throw std::invalid_argument("indeterminate result shape for empty frame");
    auto out = allocate(element_form(type), type.shape);
    const auto n = out.size();
    if (!n)
        return out;
    const auto width = value.size();
    for (size_t i = 0; i < width; ++i)
        assign(out, i, value, i);
    std::visit(
        [&](auto& data) {
            if constexpr (requires { data.data(); }) {
                if (width == 1)
                    std::fill_n(data.data() + 1, n - 1, data[0]);
                else
                    for (auto done = width; done < n;) {
                        const auto amount = std::min(done, n - done);
                        std::copy_n(data.data(), amount, data.data() + done);
                        done += amount;
                    }
            } else
                throw std::logic_error("unexpected fill storage");
        },
        out.payload->edit());
    return out;
}
size_t length(P n) {
    return n->form ? unknown : count(*n);
}
V interval(const V& amount, P n, bool take, bool reverse) {
    if (n->form || amount.form)
        return form(Kind::integer, vector_shape(unknown));
    const auto len = length(n);
    const auto [lo, hi] = slice_bounds(amount, len, take);
    auto out = allocate(form(Kind::integer), vector_shape(hi - lo));
    auto& seq = out.write<Numbers>();
    for (size_t j = lo; j < hi; ++j)
        seq[j - lo] = Exact(Integer::natural(reverse ? len - 1 - j : j));
    return out;
}
} // namespace

HAP_ENTRY P hp_fill(P value, P data, P, Site site) {
    return result(site, [&] { return fill(*value, data->shape, data->form); });
}
HAP_ENTRY P hp_virtual_extent(P, P n, P, Site site) {
    // Match ⍳ even if later operations never need a concrete cell.
    return result(site, [&] { return n->form ? form(Kind::integer) : natural(count(*n)); });
}
HAP_ENTRY P hp_virtual_represent(P target, P n, P, Site site) {
    return result(site, [&] {
        if (!target->form || !target->scalar() || target->kind != Kind::i32)
            throw std::logic_error("invalid target for checked index conversion");
        if (n->form)
            return form(Kind::alternative);
        const auto size = length(n);
        constexpr size_t limit = size_t(INT32_MAX) + 1;
        if (size > limit)
            return tag("mismatch", natural(limit));
        return tag("packed", V{Kind::i32, vector_shape(size), false, Storage::indices_i32(uint32_t(size))});
    });
}
HAP_ENTRY P hp_virtual_fill(P value, P n, P, Site site) {
    return result(site, [&] { return fill(*value, vector_shape(length(n)), n->form); });
}
HAP_ENTRY P hp_virtual_length(P, P n, P, Site) {
    return keep(*n);
}
HAP_ENTRY P hp_virtual_shape(P, P n, P, Site site) {
    return result(site, [&] {
        if (n->form)
            return form(Kind::integer, vector_shape(1));
        return stored(Kind::integer, n->get<Numbers>(), vector_shape(1));
    });
}
HAP_ENTRY P hp_virtual_select(P n, P key, Site axis, Site site) {
    return result(site, [&] {
        // positions() reads only shape and form from its first argument.
        const V frame{Kind::integer, vector_shape(length(n)), n->form, {}};
        auto selection = positions(frame, *key, axis);
        if (n->form || key->form)
            return form(Kind::integer, selection.shape);
        auto out = allocate(form(Kind::integer), selection.shape);
        auto& dst = out.write<Numbers>();
        for (size_t i = 0; i < selection.positions.size(); ++i)
            dst[i] = Exact(Integer::natural(selection.positions[i]));
        return out;
    });
}
HAP_ENTRY P hp_virtual_take(P amount, P n, P, Site site) {
    return result(site, [&] { return interval(*amount, n, true, false); });
}
HAP_ENTRY P hp_virtual_drop(P amount, P n, P, Site site) {
    return result(site, [&] { return interval(*amount, n, false, false); });
}
HAP_ENTRY P hp_virtual_take_reversed(P amount, P n, Site, Site site) {
    return result(site, [&] { return interval(*amount, n, true, true); });
}
HAP_ENTRY P hp_virtual_drop_reversed(P amount, P n, Site, Site site) {
    return result(site, [&] { return interval(*amount, n, false, true); });
}
} // namespace hap::rt

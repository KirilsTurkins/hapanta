#include "array/array.hpp"
#include "array/mix.hpp"
#include "core/record_shape.hpp"
#include "core/slice.hpp"
#include "core/restart.hpp"

#include <algorithm>
#include <cstring>
#include <numeric>

namespace hap::rt {
std::pair<size_t, size_t> slice_bounds(const V& n, size_t len, bool take) {
    const auto amount = index(n);
    const auto distance = amount < 0 ? uint64_t{0} - uint64_t(amount) : uint64_t(amount);
    if (distance > len)
        throw std::out_of_range("count exceeds leading length");
    const auto edge = amount < 0 ? len - distance : distance;
    return (amount >= 0) == take ? std::pair<size_t, size_t>{0, edge} : std::pair<size_t, size_t>{edge, len};
}
namespace {
V reshape(const V& b, const Shape& s) {
    if (volume(s) != b.size())
        throw std::invalid_argument("reshape requires an exact element count");
    if (b.scalar() && !s.empty() &&
        (b.kind == Kind::record || b.kind == Kind::box || b.kind == Kind::unit || b.kind == Kind::opaque))
        return assemble({b}, s);
    if (!b.scalar() && s.empty() && !b.form)
        return slice_item(b, 0);
    V out = b;
    out.shape = s;
    return out;
}
V dimensions(const V& x) {
    Numbers shape;
    for (auto& axis : x.shape) {
        if (axis.length == unknown)
            return form(Kind::integer, vector_shape(x.shape.size()));
        shape.emplace_back(Integer::natural(axis.length));
    }
    return stored(Kind::integer, std::move(shape), vector_shape(x.shape.size()));
}
V reshape_to(const V& dims, const V& data) {
    if (dims.kind != Kind::integer || dims.shape.size() > 1 || dims.form)
        throw std::invalid_argument("reshape needs concrete integer dimensions");
    Shape shape;
    for (const auto& d : dims.get<Numbers>()) {
        auto n = d.n.unsigned64();
        if (n > INT64_MAX)
            throw std::overflow_error("dimension out of range");
        shape.push_back({"", n, {}});
    }
    validate(shape);
    return reshape(data, shape);
}
V iota(const V& n) {
    if (n.form)
        return form(Kind::integer, vector_shape(unknown));
    const auto len = count(n);
    Numbers seq;
    if (len > seq.max_size())
        throw std::overflow_error("array exceeds addressable size");
    seq.reserve(len);
    for (size_t i = 0; i < len; ++i)
        seq.emplace_back(Integer::natural(i));
    return stored(Kind::integer, std::move(seq), vector_shape(len));
}

// Source-level arrays remain immutable. A last-use call supplies a
// writable slot only when no other SSA name can observe the transfer.
// Preserve normal allocation for records, boxed prototypes and views.
bool recyclable(const V& x) {
    return x.writable() && (fixed(x.kind) || floating(x.kind) || exact(x.kind) || x.kind == Kind::flag ||
                            x.kind == Kind::text);
}
V major_slice(const V& n, const V& x, bool take, bool reverse = false, V* slot = nullptr,
              bool borrow = false) {
    if (take && n.form && !n.scalar())
        return mix_as(n, x, reverse);
    if (x.shape.empty())
        throw std::invalid_argument("take and drop need an array");
    const auto len = x.shape[0].length;
    if (len == unknown || n.form) {
        auto t = describe_value(x);
        t.shape[0].length = unknown;
        return t;
    }
    const auto [lo, hi] = slice_bounds(n, len, take);
    if (borrow && !x.form && slice_type(x.kind))
        return borrow_slice(x, lo, hi);
    if (slot && !reverse && len && !lo && recyclable(x)) {
        const auto count = hi * (x.size() / len);
        const bool resized = std::visit(
            [&](auto& items) {
                if constexpr (requires {
                                  items.data();
                                  items.resize(count);
                              }) {
                    // Avoid keeping a large allocation alive for a tiny result.
                    if (items.capacity() > 4096 && count < items.capacity() / 4)
                        return false;
                    items.resize(count);
                    return true;
                } else
                    return false;
            },
            slot->payload->edit());
        if (resized) {
            slot->shape[0].length = hi;
            return std::move(*slot);
        }
    }
    return slice(x, 0, lo, hi, reverse);
}
V reverse_or_rotate(P n, const V& x) {
    if (x.shape.empty())
        throw std::invalid_argument("⌽ needs an array");
    const auto length = x.shape.front().length;
    if (n && (n->kind != Kind::integer || !n->scalar()))
        throw std::invalid_argument("rotation expects one ℤ");
    if (x.form || length == 0)
        return x;
    if (n && n->form)
        return describe_value(x);
    if (!n)
        return slice(x, 0, 0, length, true);
    auto size = Integer::natural(length);
    auto r = divide(n->get<Numbers>()[0].n, size).second;
    return rotate(x, (r.neg() ? r + size : r).unsigned64());
}
V concat(const V& x, const V& y, V* slot = nullptr) {
    if (x.kind == Kind::text && y.kind == Kind::text && x.scalar() && y.scalar()) {
        if (x.form || y.form)
            return form(Kind::text);
        if (slot && &x != &y && x.writable()) {
            slot->write<Strings>()[0].append(string(y));
            return std::move(*slot);
        }
        return text(string(x) + string(y));
    }
    if (x.shape.empty() || x.shape.size() != y.shape.size() ||
        !std::equal(x.shape.begin() + 1, x.shape.end(), y.shape.begin() + 1) ||
        x.shape[0].name != y.shape[0].name)
        throw std::invalid_argument("concatenation requires compatible arrays");
    V merged;
    if (x.kind != Kind::box || y.kind != Kind::box) {
        auto left = element_form(x), right = element_form(y);
        if (!identical(left, right)) {
            // Typed empty arrays establish a contract. Do not silently
            // widen them on the first insertion.
            if (x.form || y.form || !x.size() || !y.size() || !join_record_shape(left, right))
                throw std::invalid_argument("concatenation requires compatible arrays");
            merged = std::move(left);
        }
    }
    auto shape = x.shape;
    auto& len = shape[0].length;
    if (len == unknown || y.shape[0].length == unknown)
        len = unknown;
    else if (len >= unknown - y.shape[0].length)
        throw std::overflow_error("concatenation length overflow");
    else
        len += y.shape[0].length;
    if (x.form || y.form) {
        auto t = element_form(x);
        t.shape = shape;
        return t;
    }
    if (slot && &x != &y && x.writable()) {
        // Appending preserves even a heterogeneous left box prototype.
        // Leave mixed column layouts to the ordinary shape-aware join.
        const bool appended = std::visit(
            [&](auto& items) {
                if constexpr (requires {
                                  items.capacity();
                                  items.data();
                              }) {
                    using Buffer = std::decay_t<decltype(items)>;
                    const auto* suffix = y.payload->get_if<Buffer>();
                    if (!suffix)
                        return false;
                    if (volume(shape) > items.max_size())
                        throw std::overflow_error("array exceeds addressable size");
                    items.insert(items.end(), suffix->begin(), suffix->end());
                    return true;
                } else
                    return false;
            },
            slot->payload->edit());
        if (appended) {
            slot->shape = std::move(shape);
            if (merged.form)
                slot->payload->set_element(std::move(merged));
            return std::move(*slot);
        }
    }
    auto joined = concatenate(x, y, shape, 1);
    if (merged.form)
        joined.payload->set_element(std::move(merged));
    return joined;
}
V columns(P left, const V& right) {
    auto col = [](const V& v) {
        if (named(v.shape) || v.shape.size() > 2 || v.shape.empty())
            throw std::invalid_argument("expected a positional vector or matrix");
        if (v.shape.size() == 2)
            return v;
        return reshape(v, {{"", v.size(), {}}, {"", 1, {}}});
    };
    auto r = col(right);
    if (!left)
        return r;
    auto l = col(*left);
    if (l.shape[0] != r.shape[0] || !identical(element_form(l), element_form(r)))
        throw std::invalid_argument("column heights or element forms differ");
    const auto m = l.shape[1].length, n = r.shape[1].length;
    auto shape = l.shape;
    if (m == unknown || n == unknown)
        shape[1].length = unknown;
    else if (m >= unknown - n)
        throw std::overflow_error("column count overflow");
    else
        shape[1].length = m + n;
    if (l.form || r.form) {
        auto t = element_form(l);
        t.shape = shape;
        return t;
    }
    return concatenate(l, r, shape, shape[0].length);
}
V split(const V& x) {
    if (x.scalar())
        throw std::invalid_argument("↓ needs an array");
    auto inner = element_form(x);
    inner.shape.assign(x.shape.begin() + 1, x.shape.end());
    auto proto = box(inner);
    Shape shape{x.shape[0]};
    if (x.form) {
        proto.shape = shape;
        return proto;
    }
    auto out = allocate(proto, shape);
    for (size_t i = 0; i < shape[0].length; ++i)
        assign(out, i, box(select(x, natural(i))));
    return out;
}
V mix(const V& x) {
    if (x.kind == Kind::record)
        return mix_records(x);
    if (x.kind != Kind::box || x.shape.size() != 1)
        throw std::invalid_argument("↑ expects a vector of boxes");
    auto proto = open(element_form(x));
    if (x.form) {
        proto.shape = append(x.shape, proto.shape);
        return proto;
    }
    Cells items;
    for (auto& item : x.get<Cells>())
        items.push_back(open(item));
    return assemble(items, x.shape, proto);
}
} // namespace

V ravel(const V& x) {
    return reshape(x, vector_shape(x.size()));
}
V box(V content) {
    const bool type = content.form;
    auto out = stored(Kind::box, Cells{std::move(content)});
    out.form = type;
    return out;
}
V open(const V& x) {
    if (x.kind != Kind::box || !x.scalar())
        throw std::invalid_argument("⊃ expects one box");
    return x.get<Cells>().at(0);
}

HAP_ENTRY P hp_checked_array(P, P x, P, Site site) {
    if (x->scalar())
        fault(site, "⌽ needs an array");
    return keep(*x);
}
HAP_ENTRY P hp_take_reversed(P n, P x, Site original, Site site) {
    if (x->scalar())
        fault(original, "⌽ needs an array");
    return result(site, [&] { return major_slice(*n, *x, true, true); });
}
HAP_ENTRY P hp_drop_reversed(P n, P x, Site original, Site site) {
    if (x->scalar())
        fault(original, "⌽ needs an array");
    return result(site, [&] { return major_slice(*n, *x, false, true); });
}
HAP_ENTRY P hp_transposed_shape(P, P x, P, Site site) {
    return result(site, [&] {
        auto t = *x;
        std::reverse(t.shape.begin(), t.shape.end());
        return dimensions(t);
    });
}

HAP_ENTRY P hp_consume_take(P n, V* x, P, Site site) {
    return result(site, [&] { return major_slice(*n, *x, true, false, x); });
}
HAP_ENTRY P hp_consume_drop(P n, V* x, P, Site site) {
    return result(site, [&] { return major_slice(*n, *x, false, false, x); });
}
HAP_ENTRY P hp_consume_join(V* x, P y, P, Site site) {
    return result(site, [&] { return concat(*x, *y, x); });
}
HAP_ENTRY P hp_tail_join(P x, P y, P, Site site) {
    return result(site, [&] {
        auto* prefix = release_index_prefix(x);
        auto value = concat(*x, *y, restart_argument(x));
        if (prefix)
            *prefix = value;
        return value;
    });
}

#define STRUCTURE_ONE(op, body)                                                                              \
    HAP_ENTRY P hp_##op(P, P b, P, Site s) {                                                                \
        return result(s, [&] { return body; });                                                              \
    }
#define STRUCTURE_TWO(op, body)                                                                              \
    HAP_ENTRY P hp_##op(P a, P b, P, Site s) {                                                              \
        return result(s, [&] { return body; });                                                              \
    }

STRUCTURE_ONE(shape, dimensions(*b))
STRUCTURE_ONE(length, b->scalar()                          ? integer(1)
                      : b->shape.front().length == unknown ? form(Kind::integer)
                                                           : natural(b->shape.front().length))
STRUCTURE_ONE(transposed_length, b->scalar()                         ? integer(1)
                                 : b->shape.back().length == unknown ? form(Kind::integer)
                                                                     : natural(b->shape.back().length))
STRUCTURE_ONE(iota, iota(*b))

STRUCTURE_ONE(ravel, ravel(*b))
STRUCTURE_ONE(reverse, reverse_or_rotate(nullptr, *b))
STRUCTURE_ONE(transpose, transpose(*b))
STRUCTURE_ONE(column, columns(nullptr, *b))
STRUCTURE_ONE(box, box(*b))
STRUCTURE_ONE(open, open(*b))
STRUCTURE_ONE(split, split(*b))
STRUCTURE_ONE(mix, mix(*b))
STRUCTURE_TWO(reshape, reshape_to(*a, *b))
STRUCTURE_ONE(borrow_ravel, ravel(*b))
STRUCTURE_TWO(borrow_reshape, reshape_to(*a, *b))
STRUCTURE_TWO(borrow_take, major_slice(*a, *b, true, false, nullptr, true))
STRUCTURE_TWO(borrow_drop, major_slice(*a, *b, false, false, nullptr, true))
STRUCTURE_TWO(join, concat(*a, *b))
STRUCTURE_TWO(take, major_slice(*a, *b, true))
STRUCTURE_TWO(drop, major_slice(*a, *b, false))
STRUCTURE_TWO(rotate, reverse_or_rotate(a, *b))
STRUCTURE_TWO(columns, columns(a, *b))
STRUCTURE_TWO(repeat, repeat(*a, *b))
#undef STRUCTURE_ONE
#undef STRUCTURE_TWO

HAP_ENTRY P hp_div(P, P, P, Site);
HAP_ENTRY P hp_floor(P, P, P, Site);
HAP_ENTRY P hp_push(P, P, P, Site);
HAP_ENTRY P hp_stack(P, uint64_t, P, Site);

HAP_ENTRY P hp_block_shape(P width, P data, uint64_t columns, Site sites) {
    uint64_t k;
    if (width->kind == Kind::integer && width->scalar() && !width->form && data->shape.size() == 1 &&
        data->size() <= INT64_MAX && width->get<Numbers>().front().n.fits_unsigned(k) && k &&
        k <= INT64_MAX && data->size() % k == 0) {
        auto n = data->size() / k;
        if (columns)
            std::swap(n, k);
        // Changing the axes retains the data buffer, including columns
        // and record prototypes in an empty vector.
        return keep({data->kind, {{"", n, {}}, {"", k, {}}}, data->form, data->payload});
    }
    // Preserve error order for zero divisors, non-exact extents,
    // oversized dimensions and nonvector inputs.
    auto next = [&] {
        auto site = sites;
        sites += std::strlen(site) + 1;
        return site;
    };
    auto size = hp_length(nullptr, data, nullptr, next());
    auto quotient = hp_div(size, width, nullptr, next());
    auto extent = hp_floor(nullptr, quotient, nullptr, next());
    auto list = hp_push(nullptr, columns ? width : extent, nullptr, next());
    list = hp_push(list, columns ? extent : width, nullptr, next());
    auto shape = hp_stack(list, 1, nullptr, next());
    return hp_reshape(shape, data, nullptr, sites);
}
} // namespace hap::rt

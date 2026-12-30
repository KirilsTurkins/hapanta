#include "core/fixed.hpp"
#include "common/kind_name.hpp"
#include "core/columns.hpp"
#include "core/seal.hpp"
#include "core/record_shape.hpp"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>

namespace hap::rt {
thread_local Arena arena;
void HandleStack::release(V& v) noexcept {
    if (v.kind != Kind::integer || !v.scalar() || !v.payload || v.payload.use_count() != 1 || v.form)
        return;
    auto values = std::get_if<Numbers>(&v.payload->edit());
    if (!values || values->capacity() != 1 || v.payload->has_element())
        return;
    values->clear();
    unused[count++] = std::move(v.payload);
}
V HandleStack::integer(int64_t n) {
    if (count) {
        auto storage = std::move(unused[--count]);
        std::get<Numbers>(storage->edit()).emplace_back(n);
        return {Kind::integer, {}, false, std::move(storage)};
    }
    Numbers values;
    values.emplace_back(n);
    return stored(Kind::integer, std::move(values));
}
V integer(int64_t n) {
    return arena.values.integer(n);
}
[[noreturn]] void fault(Site site, const std::string& msg, size_t i) {
    std::string message = (site && *site ? std::string(site) + ": " : "") + msg;
    if (arena.current_index != unknown) {
        message += " at index " + std::to_string(arena.current_index);
        if (i != unknown && i != 0)
            message += ", element " + std::to_string(i);
    } else if (i != unknown)
        message += " at index " + std::to_string(i);
    throw Fault(message);
}
const char* spelling(Kind k) {
    return kind_names[static_cast<unsigned>(k)];
}
Kind kind_of(std::string_view name) {
    // The common case is a primitive form reconstructed from a literal.
    if (name == "text")
        return Kind::text;
    if (name == "ℤ")
        return Kind::integer;
    if (name == "u8")
        return Kind::u8;
    if (name == "flag")
        return Kind::flag;
    if (name == "i32")
        return Kind::i32;
    for (unsigned i = 0; i <= static_cast<unsigned>(Kind::unit); ++i) {
        const auto k = static_cast<Kind>(i);
        if (name == spelling(k))
            return k;
    }
    throw std::invalid_argument("unknown form " + std::string(name));
}

V complete_record(V x) {
    if (x.kind != Kind::record)
        return x;
    const auto& fields = x.get<Fields>();
    x.form = std::all_of(fields.begin(), fields.end(), [](const auto& pair) { return pair.second.form; });
    return x;
}
V element_form(const V& x) {
    if (x.form) {
        auto e = x;
        e.shape.clear();
        return e;
    }
    if (x.kind == Kind::opaque)
        return opaque_element(x);
    if (x.kind != Kind::record && x.kind != Kind::box && x.kind != Kind::alternative)
        return form(x.kind);
    if (!x.scalar())
        return x.payload->element();
    if (x.kind == Kind::box) {
        auto box = stored(Kind::box, Cells{describe_value(x.get<Cells>()[0])});
        box.form = true;
        return box;
    }
    Fields fields;
    for (const auto& [key, v] : x.get<Fields>())
        fields.emplace(key, describe_value(v));
    return complete_record(record(std::move(fields)));
}
V describe_value(const V& x) {
    if (x.form)
        return x;
    auto t = element_form(x);
    t.shape = x.shape;
    return t;
}

namespace {
template <class T> V dense(Kind k, const Shape& s, size_t n) {
    if (n > std::vector<T>().max_size())
        throw std::overflow_error("array exceeds addressable size");
    return stored(k, std::vector<T>(n), s);
}
template <class T> void copy_element(V& dst, size_t di, const V& src, size_t si) {
    dst.write<T>().at(di) = src.get<T>().at(si);
}
} // namespace
V allocate(const V& proto, const Shape& shape) {
    validate(shape);
    const auto n = volume(shape);
    if (n == unknown)
        throw std::invalid_argument("cannot allocate an array of unknown length");
    const auto k = proto.kind;
    switch (k) {
    case Kind::f32:
        return dense<float>(k, shape, n);
    case Kind::f64:
        return dense<double>(k, shape, n);

    case Kind::flag:
        return dense<uint8_t>(k, shape, n);
    case Kind::text:
        return dense<std::string>(k, shape, n);
    case Kind::character:
        return dense<uint32_t>(k, shape, n);
    case Kind::record:
    case Kind::box:
    case Kind::unit:
    case Kind::verb:
    case Kind::opaque:
    case Kind::alternative:
    case Kind::request:
    case Kind::view:
        if (shape.empty())
            return k == Kind::unit ? unit() : V{};
        return stored(k, Cells(n), shape, element_form(proto));
    case Kind::any:
        if (n)
            throw std::invalid_argument("cannot allocate an array with no element form");
        return stored(k, Cells{}, shape);
    default:
        if (fixed(k))
            return with_fixed(k, [&]<class T> { return dense<T>(k, shape, n); });
        return dense<Exact>(k, shape, n);
    }
}
V cell(const V& x, size_t i) {
    if (x.form)
        return element_form(x);
    if (i >= x.size())
        throw std::out_of_range("element index out of bounds");
    if (x.scalar())
        return x;
    if (x.payload->get_if<Cells>())
        return x.get<Cells>().at(i);
    if (columnar(x))
        return read_row(x, i);
    auto item = allocate(form(x.kind), {});
    assign(item, 0, x, i);
    return item;
}

void assign(V& dst, size_t di, const V& src, size_t si) {
    if (dst.scalar() && (dst.kind == Kind::any || dst.kind == Kind::unit)) {
        if (di)
            throw std::out_of_range("scalar destination index");
        dst = cell(src, si);
        return;
    }
    if (src.form || dst.form)
        throw std::invalid_argument("a form cannot supply an element");
    if (src.kind != dst.kind && dst.kind != Kind::alternative)
        throw std::invalid_argument("different element forms");
    switch (dst.kind) {
    case Kind::i32:
        if (!src.payload || src.payload->slice())
            return copy_element<Ints>(dst, di, src, si);
        dst.write<Ints>().at(di) = src.payload->i32_at(si);
        return;
    case Kind::f32:
        return copy_element<Singles>(dst, di, src, si);
    case Kind::f64:
        return copy_element<Doubles>(dst, di, src, si);

    case Kind::flag:
        return copy_element<Flags>(dst, di, src, si);
    case Kind::text:
        return copy_element<Strings>(dst, di, src, si);
    case Kind::character:
        return copy_element<Characters>(dst, di, src, si);
    default:
        if (fixed(dst.kind))
            return with_fixed(dst.kind, [&]<class T> { copy_element<std::vector<T>>(dst, di, src, si); });
        if (exact(dst.kind))
            return copy_element<Numbers>(dst, di, src, si);
        if (!dst.scalar())
            dst.write<Cells>().at(di) = cell(src, si);
        else
            dst = cell(src, si);
    }
}

V assemble(const Cells& cells, const Shape& outer, V empty) {
    if (volume(outer) != cells.size())
        throw std::logic_error("wrong cell count in assembly");
    if (cells.empty() && empty.kind == Kind::any && !empty.form)
        return allocate(form(Kind::any), outer);
    auto proto = cells.empty() ? std::move(empty) : describe_value(cells.front());
    const auto axes = append(outer, proto.shape);
    if (cells.empty() && volume(proto.shape) == unknown)
        throw std::invalid_argument("cannot determine the result shape of an empty frame");
    if (!cells.empty() && cells.front().form) {
        for (auto& c : cells)
            if (!identical(c, proto))
                throw std::invalid_argument("nonuniform result forms");
        proto.shape = axes;
        return proto;
    }
    if (outer.empty())
        return cells.front();
    V out = allocate(element_form(proto), axes);
    size_t i = 0;
    for (const auto& c : cells) {
        if (c.form || c.shape != proto.shape || c.kind != proto.kind)
            throw std::invalid_argument("incompatible cells in stack or result");
        if (c.kind == Kind::record || c.kind == Kind::opaque) {
            const auto actual = describe_value(c);
            if (!identical(actual, proto)) {
                if (!join_record_shape(proto, actual))
                    throw std::invalid_argument("incompatible cells in stack or result");
                out.payload->set_element(element_form(proto));
            }
        }
        for (size_t j = 0, k = c.size(); j < k; ++j)
            assign(out, i++, c, j);
    }
    return out;
}
V select_cells(const V& x, const Shape& shape, const std::vector<size_t>& indices) {
    if (x.form) {
        auto t = element_form(x);
        t.shape = shape;
        return t;
    }
    if (indices.size() != volume(shape))
        throw std::logic_error("incorrect gather shape");
    if (columnar(x) && !shape.empty())
        return transform_columns(x, [&](const V& v, const auto&) { return select_cells(v, shape, indices); });
    V out = allocate(element_form(x), shape);
    for (size_t i = 0; i < indices.size(); ++i)
        assign(out, i, x, indices[i]);
    return out;
}
bool truth(const V& v) {
    if (v.kind != Kind::flag || !v.scalar() || v.form)
        throw std::invalid_argument("expected one flag");
    return v.get<Flags>()[0] != 0;
}
int64_t index(const V& x) {
    if (x.kind != Kind::integer || !x.scalar() || x.form)
        throw std::invalid_argument("expected one ℤ index");
    return x.get<Numbers>()[0].n.signed64();
}
size_t count(const V& x) {
    const auto i = index(x);
    if (i < 0)
        throw std::invalid_argument("expected a nonnegative length");
    return static_cast<size_t>(i);
}
const std::string& string(const V& x) {
    if (!x.scalar() || x.form || x.kind != Kind::text)
        throw std::invalid_argument("expected one text");
    return x.get<Strings>()[0];
}
} // namespace hap::rt

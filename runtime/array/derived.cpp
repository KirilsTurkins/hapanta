#include "array/array.hpp"
#include "array/binary.hpp"
#include "core/fixed.hpp"

#include "core/slice.hpp"

#include <algorithm>
#include <bit>

namespace hap::rt {
namespace {
V matrix_items(const Cells& cells, const Shape& outer, V proto, bool prediction) {
    if (prediction) {
        auto t = describe_value(proto);
        t.shape = append(outer, t.shape);
        return t;
    }
    return assemble(cells, outer, describe_value(proto));
}
// A scalar radix denotes the shortest nonempty vector of digits.
// Powers of two read the existing limbs, with no successive divisions.
size_t minimal_digits(const Integer& base, const Integer& number, Numbers* output) {
    uint64_t small;
    if (base.fits_unsigned(small) && std::has_single_bit(small)) {
        const auto width = unsigned(std::countr_zero(small));
        const auto count = std::max<size_t>(1, (number.bits() + width - 1) / width);
        if (output) {
            output->reserve(count);
            for (size_t i = count; i-- > 0;)
                output->emplace_back(Integer::natural(number.extract(i * width, width)));
        }
        return count;
    }
    auto x = number;
    size_t count = 0;
    do {
        auto [q, r] = divide(x, base);
        if (output)
            output->emplace_back(std::move(r));
        ++count;
        x = std::move(q);
    } while (!x.zero());
    if (output)
        std::reverse(output->begin(), output->end());
    return count;
}
V radix(const V& bases, const V& data, bool encode) {
    if (bases.kind != Kind::integer || (data.kind != Kind::integer && (encode || !fixed(data.kind))) ||
        named(bases.shape) || named(data.shape) || bases.shape.size() > 1 || (encode && !data.scalar()) ||
        (!encode && (data.shape.size() != 1 || (!bases.scalar() && bases.shape != data.shape))))
        throw std::invalid_argument("invalid radix shapes");
    if (bases.form || data.form) {
        if (encode && bases.scalar())
            return form(Kind::integer, vector_shape(unknown));
        return form(Kind::integer, encode ? bases.shape : Shape{});
    }
    const auto& radices = bases.get<Numbers>();
    for (auto& m : radices)
        if (m.n < 2)
            throw std::invalid_argument("each radix must be at least two");
    if (encode) {
        const auto& nums = data.get<Numbers>();
        const auto& value = nums[0].n;
        if (value.neg())
            throw std::invalid_argument("cannot encode a negative number");
        if (bases.scalar()) {
            Numbers digits;
            auto n = minimal_digits(radices[0].n, value, &digits);
            return stored(Kind::integer, std::move(digits), vector_shape(n));
        }
        auto x = value;
        Numbers digits(radices.size());
        for (size_t i = radices.size(); i-- > 0;) {
            auto [q, r] = divide(x, radices[i].n);
            digits[i] = Exact(std::move(r));
            x = std::move(q);
        }
        if (!x.zero())
            throw std::invalid_argument("value exceeds radix capacity");
        return stored(Kind::integer, std::move(digits), bases.shape);
    }
    if (data.kind == Kind::u8 && bases.scalar()) {
        uint64_t base;
        if (radices[0].n.fits_unsigned(base) && base <= 256) {
            Integer decoded;
            if (!Integer::decode_bytes(byte_view(data), static_cast<unsigned>(base), 0, decoded))
                throw std::invalid_argument("digit outside its radix");
            return stored(Kind::integer, Numbers{Exact(std::move(decoded))});
        }
    }
    Integer x;
    auto digit = [&](size_t i, const Integer& d) {
        const auto& base = radices[bases.scalar() ? 0 : i].n;
        if (d.neg() || d >= base)
            throw std::invalid_argument("digit outside its radix");
        x = x * base + d;
    };
    if (fixed(data.kind)) {
        with_fixed(data.kind, [&]<class T> {
            auto values = elements<T>(data);
            for (size_t i = 0; i < values.size(); ++i)
                digit(i, widen(values[i]));
        });
    } else {
        const auto& nums = data.get<Numbers>();
        for (size_t i = 0; i < nums.size(); ++i)
            digit(i, nums[i].n);
    }
    return stored(Kind::integer, Numbers{Exact(std::move(x))});
}
} // namespace

V outer(const V& f, const V& a, const V& b, Site site) {
    auto axes = append(a.shape, b.shape);
    const auto n = volume(axes);
    if (!n || a.form || b.form) {
        auto x = element_form(a), y = element_form(b);
        auto t = invoke(f, &x, &y, site);
        return matrix_items({}, axes, t, a.form || b.form);
    }
    Cells answers;
    answers.reserve(n);
    for (size_t i = 0; i < a.size(); ++i) {
        auto x = cell(a, i);
        for (size_t j = 0; j < b.size(); ++j) {
            Scope scope;
            if (arena.current_index == unknown)
                arena.current_index = answers.size();
            auto y = cell(b, j);
            answers.push_back(invoke(f, &x, &y, site));
        }
    }
    return assemble(answers, axes);
}
size_t window_count(const V& b, size_t width) {
    if (!width || b.shape.size() != 1 || named(b.shape))
        throw std::invalid_argument("⌺ needs a positive width and positional vector");
    auto n = b.shape[0].length;
    return n == unknown ? unknown : n < width ? 0 : n - width + 1;
}
V window(const V& f, const V& b, size_t width, Site site) {
    const auto windows = window_count(b, width);
    auto frame = vector_shape(windows);
    if (!windows || b.form) {
        auto t = element_form(b);
        t.shape = vector_shape(width);
        auto item = invoke(f, nullptr, &t, site);
        return matrix_items({}, frame, item, b.form);
    }
    Cells answers;
    answers.reserve(windows);
    for (size_t i = 0; i < windows; ++i) {
        Scope scope;
        if (arena.current_index == unknown)
            arena.current_index = i;
        auto w = select(b, range(i, i + width));
        answers.push_back(invoke(f, nullptr, &w, site));
    }
    return assemble(answers, frame);
}

HAP_ENTRY P hp_iterate(P f, P b, P n, Site site) {
    return result(site, [&] {
        auto state = *b;
        for (auto steps = count(*n); steps; --steps)
            state = invoke(*f, nullptr, &state, site);
        return state;
    });
}
HAP_ENTRY P hp_rank(P a, P b, P param, Site site) {
    return result(site, [&] {
        return map_rank(field(*param, "verb"), a, b, count(field(*param, "left")),
                        count(field(*param, "right")), site);
    });
}
HAP_ENTRY P hp_outer(P a, P b, P f, Site s) {
    return result(s, [&] { return outer(*f, *a, *b, s); });
}
HAP_ENTRY P hp_window(P f, P b, P n, Site s) {
    return result(s, [&] { return window(*f, *b, count(*n), s); });
}
HAP_ENTRY P hp_arrow(P a, P b, P, Site s) {
    if (!a->form || !b->form)
        fault(s, "→ requires two forms");
    return keep(form(Kind::verb));
}
HAP_ENTRY P hp_effect_arrow(P a, P b, P, Site s) {
    if (!a->form || !b->form)
        fault(s, "⇝ requires two forms");
    return keep(form(Kind::verb));
}
HAP_ENTRY P hp_encode(P a, P b, P, Site s) {
    return result(s, [&] { return radix(*a, *b, true); });
}
HAP_ENTRY P hp_length(P, P, P, Site);
HAP_ENTRY P hp_digit_count(P a, P b, Site encode, Site length) {
    if (a->kind == Kind::integer && b->kind == Kind::integer && !a->form && !b->form && a->scalar() &&
        b->scalar()) {
        const auto& base = a->get<Numbers>()[0].n;
        const auto& value = b->get<Numbers>()[0].n;
        if (base >= 2 && !value.neg())
            return result(encode, [&] { return integer(minimal_digits(base, value, nullptr)); });
    }
    return hp_length(nullptr, hp_encode(a, b, nullptr, encode), nullptr, length);
}
V decode_radix(const V& bases, const V& digits) {
    return radix(bases, digits, false);
}
HAP_ENTRY P hp_widen(P, P raw, P, Site site) {
    return result(site, [&] {
        if (raw->form && fixed(raw->kind))
            return form(Kind::integer, raw->shape);
        return widen_fixed(*raw);
    });
}
HAP_ENTRY P hp_decode_digits(P raw, P offset, unsigned base, Site site, Site widen_site, Site adjust_site) {
    return result(site, [&] {
        if (raw->kind == Kind::u8 && !raw->form && raw->shape.size() == 1 && !named(raw->shape) &&
            (!offset || (offset->kind == Kind::u8 && !offset->form && offset->scalar()))) {
            const unsigned origin = offset ? offset->get<Bytes>()[0] : 0u;
            Integer value;
            if (Integer::decode_bytes(byte_view(*raw), base, origin, value))
                return stored(Kind::integer, Numbers{Exact(std::move(value))});
        }
        // A later failure in the producer precedes any decoding error.
        // On failed speculation replay in source order at the original sites.
        auto data = materialize(*raw);
        auto digits =
            !offset ? data : at(adjust_site, [&] { return math(Math::sub, &data, *offset, adjust_site); });
        if (!widen_site || (digits.form && fixed(digits.kind)))
            return radix(integer(base), digits, false);
        auto widened = at(widen_site, [&] { return widen_fixed(digits); });
        return radix(integer(base), widened, false);
    });
}
} // namespace hap::rt

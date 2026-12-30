#include "core/value.hpp"
#include "common/unicode.hpp"
#include "core/seal.hpp"
#include "core/fixed.hpp"
#include "core/columns.hpp"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstring>

namespace hap::rt {
namespace {
template <class T> bool equal_fp(T a, T b) {
    using U = std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t>;
    return (std::isnan(a) && std::isnan(b)) || std::bit_cast<U>(a) == std::bit_cast<U>(b);
}
// Byte agreement proves structural equality, including matching NaN
// payloads. Differing payloads still need the language's NaN rule.
template <class T> bool equal_floats(const std::vector<T>& a, const std::vector<T>& b) {
    if (a.size() != b.size())
        return false;
    if (a.empty() || (a.size() >= 16 && !std::memcmp(a.data(), b.data(), a.size() * sizeof(T))))
        return true;
    return std::ranges::equal(a, b, equal_fp<T>);
}
template <class T> std::string floating_text(T x) {
    char buffer[96];
    const auto [end, ec] = std::to_chars(buffer, buffer + sizeof(buffer), x);
    if (ec != std::errc{})
        throw std::runtime_error("cannot show floating value");
    return std::string(buffer, end);
}
} // namespace
bool identical(const V& a, const V& b) {
    if (a.kind != b.kind || a.form != b.form || a.shape != b.shape)
        return false;
    // Revision identities are public values. A cell and all other
    // resources retain their existing restrictions on comparison.
    if (a.kind == Kind::opaque && !a.form && a.payload &&
        a.payload->element().payload == revision_form().payload && b.payload &&
        b.payload->element().payload == revision_form().payload) {
        if (a.scalar())
            return a.payload == b.payload;
        return std::ranges::equal(a.get<Cells>(), b.get<Cells>(), identical);
    }
    if (a.kind == Kind::request || a.kind == Kind::verb || a.kind == Kind::opaque) {
        if (!a.form)
            throw std::invalid_argument("this value has no structural equality");
    }
    if (a.payload == b.payload)
        return true;
    if (!a.payload || !b.payload)
        return false;
    if (a.kind == Kind::opaque)
        return false;
    if (a.form && a.kind != Kind::record && a.kind != Kind::alternative && a.kind != Kind::box)
        return true;
    if (!a.form && !a.scalar() && (a.kind == Kind::record || a.kind == Kind::box) && !a.size() &&
        !identical(element_form(a), element_form(b)))
        return false;
    if (columnar(a) || columnar(b)) {
        if (columnar(a) && columnar(b)) {
            const auto& left = a.get<Columns>().values;
            const auto& right = b.get<Columns>().values;
            if (left.size() != right.size())
                return false;
            for (auto& [key, value] : left)
                if (!right.contains(key) || !identical(read_column(a, key), read_column(b, key)))
                    return false;
        } else
            for (size_t i = 0; i < a.size(); ++i)
                if (!identical(cell(a, i), cell(b, i)))
                    return false;
        return true;
    }
    if (a.payload->get_if<Fields>()) {
        const auto& left = a.get<Fields>();
        const auto& right = b.get<Fields>();
        if (left.size() != right.size())
            return false;
        for (auto& [k, v] : left) {
            auto it = right.find(k);
            if (it == right.end() || !identical(v, it->second))
                return false;
        }
        return true;
    }
    if (a.payload->get_if<Cells>())
        return std::ranges::equal(a.get<Cells>(), b.get<Cells>(), identical);
    switch (a.kind) {
    case Kind::f32:
        return equal_floats(a.get<Singles>(), b.get<Singles>());
    case Kind::f64:
        return equal_floats(a.get<Doubles>(), b.get<Doubles>());
    case Kind::i32:
        return a.get<Ints>() == b.get<Ints>();
    case Kind::flag:
        return a.get<Flags>() == b.get<Flags>();
    case Kind::text:
        return a.get<Strings>() == b.get<Strings>();
    case Kind::character:
        return a.get<Characters>() == b.get<Characters>();
    default:
        if (fixed(a.kind))
            return with_fixed(a.kind,
                              [&]<class T> { return a.get<std::vector<T>>() == b.get<std::vector<T>>(); });
        return a.get<Numbers>() == b.get<Numbers>();
    }
}

namespace {
// Widened record prototypes deliberately omit differences in field
// lengths. They can prove a match only when no such difference matters.
// Homogeneous dense columns keep their constant-time shape check.
bool needs_cells(const V& type) {
    for (const auto& axis : type.shape)
        if (axis.length == unknown)
            return true;
    if (type.kind == Kind::alternative || type.kind == Kind::box)
        return true;
    if (type.kind == Kind::record && type.payload)
        for (const auto& [key, field] : type.get<Fields>())
            if (needs_cells(field))
                return true;
    return false;
}

bool check_cells(const V& x, const V& pattern, Constraints& seen) {
    auto element = element_form(pattern);
    if (columnar(x)) {
        for (size_t i = 0; i < x.size(); ++i)
            if (!conforms(read_row(x, i), element, seen))
                return false;
    } else {
        for (const auto& item : x.get<Cells>())
            if (!conforms(item, element, seen))
                return false;
    }
    return true;
}
} // namespace

bool conforms(const V& x, const V& pattern, Constraints& seen) {
    if (!pattern.form)
        return identical(x, pattern);
    const auto choices = pattern.kind == Kind::alternative && pattern.payload;
    if (choices && pattern.scalar()) {
        if (x.form && x.kind == Kind::alternative)
            return identical(x, pattern);
        for (const auto& member : pattern.get<Cells>()) {
            auto trial = seen;
            try {
                if (conforms(x, member, trial)) {
                    seen = std::move(trial);
                    return true;
                }
            } catch (const std::invalid_argument&) {
                // Incompatible extents disqualify this branch alone.
            }
        }
        return false;
    }
    if (x.kind != pattern.kind && pattern.kind != Kind::any && !(choices && x.kind == Kind::record))
        return false;
    if (x.shape.size() != pattern.shape.size())
        return false;
    for (size_t i = 0; i < x.shape.size(); ++i) {
        if (x.shape[i].name != pattern.shape[i].name)
            return false;
        constrain(x.shape[i], pattern.shape[i], seen);
    }
    if (choices) {
        if (x.form || !x.size())
            return conforms(element_form(x), element_form(pattern), seen);
        return check_cells(x, pattern, seen);
    }
    if (pattern.kind == Kind::opaque && element_form(x).payload != pattern.payload)
        return false;
    if (pattern.kind == Kind::record) {
        if (!x.scalar() && !x.form) {
            auto type = element_form(x);
            if (x.size() && needs_cells(type))
                return check_cells(x, pattern, seen);
            return conforms(type, element_form(pattern), seen);
        }
        const auto& fields = x.get<Fields>();
        const auto& expected = pattern.get<Fields>();
        if (fields.size() != expected.size())
            return false;
        for (const auto& [key, v] : expected) {
            const auto entry = fields.find(key);
            if (entry == fields.end() || !conforms(entry->second, v, seen))
                return false;
        }
    }
    if (pattern.kind == Kind::box && pattern.payload) {
        if (!x.scalar() && !x.form) {
            if (x.size())
                return check_cells(x, pattern, seen);
            return conforms(element_form(x), element_form(pattern), seen);
        }
        if (!x.payload || !conforms(x.get<Cells>().at(0), pattern.get<Cells>().at(0), seen))
            return false;
    }
    return true;
}

void check_form(const V& data, const V& pattern) {
    if (!pattern.form)
        throw std::invalid_argument("expected a form after ∷");
    Constraints seen;
    if (!conforms(data, pattern, seen))
        throw std::invalid_argument("expected " + type_name(pattern) + ", got " + type_name(data));
}

std::string type_name(const V& x) {
    auto t = describe_value(x);
    std::string s = t.kind == Kind::opaque ? opaque_name(t) : spelling(t.kind);
    if (t.payload && t.kind == Kind::record) {
        s = "⟨";
        for (const auto& [name, v] : t.get<Fields>()) {
            if (s != "⟨")
                s += ", ";
            s += name + ": " + type_name(v);
        }
        s += "⟩";
    } else if (t.payload && t.kind == Kind::box)
        s = "⊂ " + type_name(t.get<Cells>().at(0));
    return s + describe(t.shape);
}

std::string show(const V& x) {
    if (x.form)
        return type_name(x);
    if (!x.scalar()) {
        auto s = x.shape.size() > 1 || named(x.shape) ? describe(x.shape) + " " : "";
        s += "[";
        // Formatting a flat buffer requires no scalar value handles.
        const auto append_all = [&](const auto& items, auto format) {
            for (size_t i = 0; i < items.size(); ++i) {
                if (i)
                    s += ' ';
                s += format(items[i]);
            }
        };
        switch (x.kind) {
        case Kind::f32:
            append_all(x.get<Singles>(), floating_text<float>);
            break;
        case Kind::f64:
            append_all(x.get<Doubles>(), floating_text<double>);
            break;
        case Kind::i32:
            append_all(x.get<Ints>(), [](int32_t v) { return std::to_string(v); });
            break;
        case Kind::character:
            append_all(x.get<Characters>(), scalar_string);
            break;
        case Kind::text:
            append_all(x.get<Strings>(), [](const std::string& v) -> const auto& { return v; });
            break;
        case Kind::flag:
            append_all(x.get<Flags>(), [](uint8_t v) { return v ? "true" : "false"; });
            break;
        default:
            if (fixed(x.kind))
                with_fixed(x.kind, [&]<class T> {
                    append_all(x.get<std::vector<T>>(), [](T v) { return std::to_string(v); });
                });
            else if (exact(x.kind))
                append_all(x.get<Numbers>(), [](const Exact& v) { return v.str(); });
            else
                for (size_t i = 0, n = x.size(); i < n; ++i) {
                    if (i)
                        s += ' ';
                    s += show(cell(x, i));
                }
        }
        s += ']';
        return s;
    }
    switch (x.kind) {
    case Kind::unit:
        return "⟨⟩";
    case Kind::record: {
        std::string s = "⟨";
        for (const auto& [key, v] : x.get<Fields>()) {
            if (s != "⟨")
                s += ", ";
            s += key + ": " + show(v);
        }
        return s + "⟩";
    }
    case Kind::box:
        return "⊂ " + show(x.get<Cells>().at(0));
    case Kind::flag:
        return truth(x) ? "true" : "false";
    case Kind::character:
        return scalar_string(x.get<Characters>().at(0));
    case Kind::text:
        return x.get<Strings>().at(0);
    case Kind::i32:
        return std::to_string(x.get<Ints>().at(0));
    case Kind::f32:
        return floating_text(x.get<Singles>().at(0));
    case Kind::f64:
        return floating_text(x.get<Doubles>().at(0));
    default:
        if (fixed(x.kind))
            return with_fixed(x.kind, [&]<class T> { return std::to_string(x.get<std::vector<T>>().at(0)); });
        if (exact(x.kind))
            return x.get<Numbers>().at(0).str();
        return spelling(x.kind);
    }
}
} // namespace hap::rt

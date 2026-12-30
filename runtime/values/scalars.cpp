#include "values/space.hpp"
#include "common/form_info.hpp"
#include <charconv>
#include <optional>

namespace hap::rt::transient {
Word decode_scalar(P v) {
    const auto x = borrow(v);
    if (!v->scalar())
        return x;
    if (v->form)
        return v->kind <= Kind::unit && !v->payload ? form_word(v->kind) : x;
    switch (v->kind) {
    case Kind::unit:
        return nothing;
    case Kind::flag:
        return truth_word(v->get<Flags>().front() != 0);
    case Kind::u8:
        return byte_word(v->get<Bytes>().front());
    case Kind::u32:
        return index_word(v->get<std::vector<uint32_t>>().front());
    case Kind::u64:
        if (auto result = wide_word(v->get<std::vector<uint64_t>>().front()))
            return result;
        break;
    case Kind::i64:
        if (auto result = fixed_word(v->get<std::vector<int64_t>>().front()))
            return result;
        break;
    case Kind::integer: {
        int64_t n;
        if (v->get<Numbers>().front().n.fits_signed(n))
            if (auto result = number_word(n))
                return result;
        break;
    }
    default:
        break;
    }
    return x;
}

namespace {
Word invert(Word x) {
    return x == no ? yes : x == yes ? no : 0;
}
Word length(Word x) {
    if (auto v = handle(x)) {
        if (!v->scalar()) {
            const auto n = v->shape.front().length;
            return n > INT64_MAX ? 0 : number_word(static_cast<int64_t>(n));
        }
    } else if (auto node = node_of(x)) {
        if (node->layout == Layout::vector_form)
            return 0;
        if (leading_extent(node->layout))
            return number_word(node->size);
    }
    return number_word(1);
}
enum class Op { equal, ne, lt, le, gt, ge, add, sub, mul, min, max };
template <Op op> Word calculate(Word x, Word y, Space* space) {
    auto a = scalar(x), b = scalar(y);
    if constexpr (op == Op::equal || op == Op::ne) {
        if ((a == yes || a == no) && (b == yes || b == no))
            return truth_word((a == b) == (op == Op::equal));
        std::string_view left, right;
        if (text_span(x, left) && text_span(y, right))
            return truth_word((left == right) == (op == Op::equal));
        if (object(x, Layout::integers) || object(y, Layout::integers)) {
            auto node = object(x, Layout::integers);
            auto value = node ? b : a;
            if (!node)
                node = object(y, Layout::integers);
            if ((value & mask) != number_tag)
                return 0;
            auto flags = space->take<uint8_t>(node->size);
            if (!flags)
                return 0;
            auto values = static_cast<const Word*>(node->data);
            for (size_t i = 0; i < node->size; ++i)
                flags[i] = (values[i] == value) == (op == Op::equal);
            return space->put(Layout::flags, flags, node->size);
        }
        if ((handle(x) && !handle(x)->scalar()) || (handle(y) && !handle(y)->scalar()) ||
            object(x, Layout::strings) || object(y, Layout::strings))
            return text_equal(x, y, *space, op == Op::equal);
    }
    if constexpr (op == Op::gt || op == Op::lt || op == Op::ge || op == Op::le) {
        const bool right = (b & mask) == byte_tag;
        std::string_view bytes;
        if ((right || (a & mask) == byte_tag) && byte_span(right ? x : y, bytes)) {
            auto out = space->take<uint8_t>(std::max<size_t>(1, bytes.size()));
            if (!out)
                return 0;
            auto constant = static_cast<uint8_t>((right ? b : a) >> 3);
            for (size_t i = 0; i < bytes.size(); ++i) {
                auto value = static_cast<uint8_t>(bytes[i]);
                auto lhs = right ? value : constant;
                auto rhs = right ? constant : value;
                out[i] = op == Op::gt   ? lhs > rhs
                         : op == Op::lt ? lhs < rhs
                         : op == Op::ge ? lhs >= rhs
                                        : lhs <= rhs;
            }
            return space->put(Layout::flags, out, bytes.size());
        }
    }
    if constexpr (op == Op::add || op == Op::sub) {
        if (object(x, Layout::indices))
            return shift_indices(x, y, *space, op == Op::sub);
        if constexpr (op == Op::add)
            if (object(y, Layout::indices))
                return shift_indices(y, x, *space, false);
    }
    if constexpr (op == Op::add || op == Op::mul || op == Op::sub) {
        auto first = object(a, Layout::integers);
        auto items = first ? first : object(b, Layout::integers);
        auto value = first ? b : a;
        if (items && (value & mask) == number_tag && items->size <= 64) {
            auto out = space->take<Word>(std::max<uint32_t>(items->size, 1));
            if (!out)
                return 0;
            auto in = static_cast<const Word*>(items->data);
            for (size_t i = 0; i < items->size; ++i) {
                out[i] = first ? calculate<op>(in[i], value, space) : calculate<op>(value, in[i], space);
                if (!out[i])
                    return 0;
            }
            return space->put(Layout::integers, out, items->size);
        }
    }
    const auto tag = a & mask;
    if (tag != (b & mask) || (tag != number_tag && tag != byte_tag && tag != fixed_tag && tag != index_tag))
        return 0;
    if (tag == index_tag && ((a ^ b) & wide_bit))
        return 0;
    const auto i = tag == index_tag ? index_number(a) : number_value(a);
    const auto j = tag == index_tag ? index_number(b) : number_value(b);
    if constexpr (op == Op::equal)
        return truth_word(i == j);
    if constexpr (op == Op::ne)
        return truth_word(i != j);
    if constexpr (op == Op::lt)
        return truth_word(i < j);
    if constexpr (op == Op::le)
        return truth_word(i <= j);
    if constexpr (op == Op::gt)
        return truth_word(i > j);
    if constexpr (op == Op::ge)
        return truth_word(i >= j);
    if constexpr (op == Op::min)
        return i < j ? a : b;
    if constexpr (op == Op::max)
        return i > j ? a : b;
    if constexpr (op == Op::add || op == Op::sub || op == Op::mul) {
        // Two signed 61-bit operands can be added and subtracted without
        // overflowing an int64_t. A product needs a separate bound.
        int64_t result;
        if constexpr (op == Op::mul) {
            if (i < INT32_MIN || i > INT32_MAX || j < INT32_MIN || j > INT32_MAX)
                return 0;
            result = i * j;
        } else
            result = op == Op::add ? i + j : i - j;
        if (tag == number_tag)
            return number_word(result);
        if (tag == fixed_tag)
            return fixed_word(result);
        if (tag == index_tag) {
            if (result < 0)
                return 0;
            if (a & wide_bit)
                return wide_word(static_cast<uint64_t>(result));
            return result > UINT32_MAX ? 0 : index_word(static_cast<uint32_t>(result));
        }
        return result < 0 || result > 255 ? 0 : byte_word(static_cast<uint8_t>(result));
    }
}

} // namespace

// A boxed argument can still hold an immediate scalar. The compiler
// has normalized both endpoints to the same closed, nonempty interval.
static Word within(Word x, Word first, Word last) {
    const auto value = scalar(x);
    return same_integer_layout(value, first) ? truth_word(value - first <= last - first) : 0;
}
HAP_ENTRY Word hp_local_within(Word x, Word first, Word last, Space*) {
    return within(x, first, last);
}
HAP_ENTRY Word hp_local_outside(Word x, Word first, Word last, Space*) {
    return invert(within(x, first, last));
}

HAP_ENTRY Word hp_local_floor_ratio(Word x, Word y, Word, Space*) {
    int64_t n, d;
    return number(x, n) && number(y, d) && n >= 0 && d > 0 ? number_word(n / d) : 0;
}
HAP_ENTRY Word hp_local_residue(Word x, Word y, Word, Space*) {
    int64_t modulus, value;
    if (!number(x, modulus) || modulus <= 0 || !number(y, value))
        return 0;
    auto r = value % modulus;
    return number_word(r < 0 ? r + modulus : r);
}
HAP_ENTRY Word hp_local_band(Word x, Word y, Word, Space*) {
    const auto a = scalar(x), b = scalar(y);
    if ((a & mask) == byte_tag && (b & mask) == byte_tag)
        return a & b;
    return 0;
}
HAP_ENTRY Word hp_local_bor(Word x, Word y, Word, Space*) {
    const auto a = scalar(x), b = scalar(y);
    if ((a & mask) == byte_tag && (b & mask) == byte_tag)
        return a | b;
    return 0;
}
HAP_ENTRY Word hp_local_bxor(Word x, Word y, Word, Space*) {
    const auto a = scalar(x), b = scalar(y);
    if ((a & mask) == byte_tag && (b & mask) == byte_tag)
        return (a ^ b) | byte_tag;
    return 0;
}
HAP_ENTRY Word hp_local_widen(Word, Word x, Word, Space*) {
    auto a = scalar(x);
    if ((a & mask) == index_tag)
        return number_word(index_number(a));
    if ((a & mask) == byte_tag || (a & mask) == fixed_tag)
        return number_word(number_value(a));
    if (auto v = handle(x); v && v->kind == Kind::i32 && v->scalar() && !v->form)
        return number_word(v->get<Ints>().front());
    return 0;
}
HAP_ENTRY Word hp_local_neg(Word, Word x, Word, Space*) {
    auto a = scalar(x);
    if ((a & mask) == number_tag)
        return number_word(-number_value(a));
    return (a & mask) == fixed_tag ? fixed_word(-number_value(a)) : 0;
}
HAP_ENTRY Word hp_local_show(Word, Word x, Word, Space* space) {
    auto a = scalar(x);
    if (a == yes || a == no)
        return space->span(Layout::text, a == yes ? "true" : "false");
    if (primitive(x) == form_word(Kind::text))
        return x;
    int64_t n;
    if ((a & mask) == number_tag || (a & mask) == byte_tag || (a & mask) == fixed_tag)
        n = number_value(a);
    else if ((a & mask) == index_tag)
        n = index_number(a);
    else if (auto v = handle(x); v && v->kind == Kind::i32 && v->scalar() && !v->form)
        n = v->get<Ints>().front();
    else
        return 0;
    auto first = space->take<char>(24);
    if (!first)
        return 0;
    auto [last, error] = std::to_chars(first, first + 24, n);
    return error == std::errc{} ? space->put(Layout::text, first, last - first) : 0;
}
HAP_ENTRY Word hp_local_same(Word x, Word y, Word, Space*) {
    return same(x, y);
}
HAP_ENTRY Word hp_local_different(Word x, Word y, Word, Space*) {
    return invert(same(x, y));
}
HAP_ENTRY Word hp_local_length(Word, Word x, Word, Space*) {
    return length(x);
}
HAP_ENTRY Word hp_local_empty_guard(Word, Word x, Word neg, Space*) {
    auto n = length(x);
    return n ? truth_word((n == number_word(0)) != bool(neg)) : 0;
}
HAP_ENTRY Word hp_local_guard(Word x, Word, Word, Space*) {
    return boolean(x);
}
HAP_ENTRY Word hp_local_not(Word, Word x, Word, Space* space) {
    if (auto bits = object(x, Layout::flags)) {
        auto flags = space->take<uint8_t>(std::max<uint32_t>(bits->size, 1));
        if (!flags)
            return 0;
        auto data = static_cast<const uint8_t*>(bits->data);
        for (size_t i = 0; i < bits->size; ++i)
            flags[i] = !data[i];
        return space->put(Layout::flags, flags, bits->size);
    }
    return invert(boolean(x));
}
HAP_ENTRY Word hp_local_and(Word x, Word y, Word, Space*) {
    auto a = boolean(x), b = boolean(y);
    return a && b ? truth_word(a == yes && b == yes) : 0;
}
HAP_ENTRY Word hp_local_or(Word x, Word y, Word, Space* space) {
    auto a = boolean(x), b = boolean(y);
    if (a && b)
        return truth_word(a == yes || b == yes);
    std::string_view left, right;
    if (!flags_span(x, left) || !flags_span(y, right) || left.size() != right.size())
        return 0;
    auto out = space->take<uint8_t>(std::max<size_t>(1, left.size()));
    if (!out)
        return 0;
    for (size_t i = 0; i < left.size(); ++i)
        out[i] = left[i] || right[i];
    return space->put(Layout::flags, out, left.size());
}
HAP_ENTRY Word hp_local_is_type(Word x, Word expected, Word invert, Space*) {
    if (auto v = handle(x))
        return truth_word((v->scalar() && v->kind <= Kind::unit && form_word(v->kind) == expected) !=
                          bool(invert));
    if (auto kind = primitive_form(x) ? x : primitive(x))
        return truth_word((kind == expected) != bool(invert));
    if (auto node = node_of(x); node && (vector_layout(node->layout) || node->layout == Layout::fields ||
                                         node->layout == Layout::box || node->layout == Layout::vector_form ||
                                         node->layout == Layout::byte_matrix))
        return truth_word(invert != 0);
    return 0;
}
HAP_ENTRY Word hp_local_type(Word, Word x, Word, Space*) {
    if (primitive_form(x))
        return x;
    if (auto v = handle(x); v && v->kind == Kind::record)
        return borrow(keep(describe_value(*v)));
    return primitive(x);
}
HAP_ENTRY Word hp_local_check(Word x, Word expected, Word, Space*) {
    auto form = scalar(expected);
    if (auto spec = object(form, Layout::vector_form)) {
        auto base = vector_element(*spec);
        std::string_view s;
        if (base == form_word(Kind::any)) {
            if (auto v = handle(x);
                v && !v->form && v->shape.size() == 1 && !named(v->shape) && v->shape[0].variable.empty())
                return x;
            return 0;
        }
        if (base == form_word(Kind::u8) && byte_span(x, s))
            return x;
        if (base == form_word(Kind::flag) && flags_span(x, s))
            return x;
        return 0;
    }
    return primitive_form(form) && primitive(x) == form ? x : 0;
}
HAP_ENTRY Word hp_local_dimension(Word x, Word length, const char* label, Space* space) {
    if (length || !label || (*label && std::string_view(label) != ":"))
        return 0;
    auto base = scalar(x);
    if (!primitive_form(base)) {
        auto fields = object(base, Layout::fields);
        if (!fields)
            return 0;
        auto data = static_cast<const Field*>(fields->data);
        for (size_t i = 0; i < fields->size; ++i)
            if (!primitive_form(scalar(data[i].value)))
                return 0;
    }
    auto data = space->take<Word>();
    if (!data)
        return 0;
    *data = base;
    return space->put(Layout::vector_form, data, 1);
}
static std::optional<Kind> value_kind(Word x) {
    if (auto v = handle(x))
        return v->kind;
    if (auto node = node_of(x)) {
        switch (node->layout) {
        case Layout::vector_form:
            x = vector_element(*node);
            if (!primitive_form(x))
                return {};
            break;
        case Layout::text:
        case Layout::strings:
            return Kind::text;
        case Layout::bytes:
        case Layout::byte_matrix:
            return Kind::u8;
        case Layout::indices:
            return Kind::u32;
        case Layout::box:
        case Layout::boxes:
            return Kind::box;
        case Layout::positions:
        case Layout::integers:
            return Kind::integer;
        case Layout::flags:
            return Kind::flag;
        case Layout::fields:
        case Layout::rows:
            return Kind::record;
        default:
            return {};
        }
    }
    const auto form = primitive_form(x) ? x : primitive(x);
    if (!form)
        return {};
    return static_cast<Kind>((form - form_tag) >> 3);
}
HAP_ENTRY Word hp_local_is_kind(Word x, Word expected, Word negate, Space*) {
    auto kind = value_kind(x);
    return kind ? truth_word(bool(expected & (Word{1} << static_cast<unsigned>(*kind))) != bool(negate)) : 0;
}
HAP_ENTRY Word hp_local_form_part(Word, Word x, FormPart part, Space* space) {
    auto v = handle(x);
    if (part == FormPart::rank) {
        if (object(x, Layout::byte_matrix))
            return number_word(2);
        auto node = node_of(x);
        return number_word(v ? static_cast<int64_t>(v->shape.size())
                           : node && (vector_layout(node->layout) || node->layout == Layout::vector_form)
                               ? 1
                               : 0);
    }
    if (part == FormPart::form)
        return is_form(x);
    if (part == FormPart::element) {
        if (v)
            return v->kind != Kind::any && v->kind <= Kind::unit && !(v->form && v->payload)
                       ? form_word(v->kind)
                       : 0;
        if (auto form = object(x, Layout::vector_form))
            return vector_element(*form);
        if (object(x, Layout::bytes) || object(x, Layout::byte_matrix))
            return form_word(Kind::u8);
        if (object(x, Layout::strings))
            return form_word(Kind::text);
        if (object(x, Layout::positions) || object(x, Layout::integers))
            return form_word(Kind::integer);
        if (object(x, Layout::indices))
            return form_word(Kind::u32);
        if (object(x, Layout::flags))
            return form_word(Kind::flag);
        return primitive_form(x) ? x : primitive(x);
    }
    if (part == FormPart::kind)
        if (auto kind = value_kind(x))
            return space->span(Layout::text, spelling(*kind));
    return 0;
}

#define VALUE_OP(name)                                                                                       \
    HAP_ENTRY Word hp_local_##name(Word x, Word y, Word, Space* space) {                                    \
        return calculate<Op::name>(x, y, space);                                                             \
    }
VALUE_OP(equal)
VALUE_OP(ne)
VALUE_OP(lt)
VALUE_OP(le)
VALUE_OP(gt)
VALUE_OP(ge)
VALUE_OP(add)
VALUE_OP(sub)
VALUE_OP(mul)
VALUE_OP(min)
VALUE_OP(max)
#undef VALUE_OP
} // namespace hap::rt::transient

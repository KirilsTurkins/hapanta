#include "core/algorithm.hpp"
#include "common/unicode.hpp"
#include "common/integer_slot.hpp"
#include "core/fixed.hpp"

#include <bit>
#include <array>
#include <charconv>
#include <cstring>
#include <iostream>
#include <mutex>

namespace hap::rt {
namespace {
// Literals are borrowed handles. Generated code may copy their payloads
// into an escaping value, but may never retire or overwrite the handle.
// The permanent owner also prevents a copy from becoming writable.
P byte_constant(uint64_t n) {
    static const auto bytes = [] {
        Cells values;
        values.reserve(256);
        for (unsigned i = 0; i < 256; ++i)
            values.push_back(stored(Kind::u8, Bytes{static_cast<uint8_t>(i)}));
        return values;
    }();
    return &bytes[static_cast<size_t>(n)];
}
// Repeated evaluation of a fixed-width literal otherwise allocates a
// vector and an arena handle each time. Share only this small range.
// Each payload is initialized on first use and cannot move on a miss.
template <Kind kind, class T> P small_fixed(T n) {
    constexpr T first = -16, limit = 16;
    if (n < first || n >= limit)
        return nullptr;
    struct Slot {
        std::once_flag initialized;
        V value;
    };
    static std::array<Slot, limit - first> values;
    auto& slot = values[static_cast<size_t>(n - first)];
    std::call_once(slot.initialized, [&] { slot.value = stored(kind, std::vector<T>{n}); });
    return &slot.value;
}
P small_integer(std::string_view literal) {
    if (literal.size() > 2)
        return nullptr;
    int n = 0;
    auto end = literal.data() + literal.size();
    auto [at, ec] = std::from_chars(literal.data(), end, n);
    if (ec != std::errc{} || at != end || n < -9)
        return nullptr;
    static const auto integers = [] {
        Cells values;
        values.reserve(109);
        for (int i = -9; i <= 99; ++i)
            values.push_back(integer(i));
        return values;
    }();
    return &integers[static_cast<size_t>(n + 9)];
}
} // namespace

HAP_ENTRY P hp_number(uint64_t bits, const char* number, const char* type, Site site) {
    const std::string_view name(type);
    if (bits < 256 && name == "u8")
        return byte_constant(bits);
    if (!bits && !number) {
        if (name == "f32") {
            static const auto zero = stored(Kind::f32, Singles{0});
            return &zero;
        }
        if (name == "f64") {
            static const auto zero = stored(Kind::f64, Doubles{0});
            return &zero;
        }
        if (name == "i32") {
            static const auto zero = stored(Kind::i32, Ints{0});
            return &zero;
        }
    }
    if (!number && name == "i64")
        if (auto literal = small_fixed<Kind::i64>(std::bit_cast<int64_t>(bits)))
            return literal;
    if (!number && name == "i32")
        if (auto literal = small_fixed<Kind::i32>(std::bit_cast<int32_t>(static_cast<uint32_t>(bits))))
            return literal;
    if (number && name == "ℤ")
        if (auto literal = small_integer(number))
            return literal;
    return result(site, [&]() -> V {
        auto k = kind_of(name);
        switch (k) {
        case Kind::i32:
            return stored(k, Ints{std::bit_cast<int32_t>(static_cast<uint32_t>(bits))});
        case Kind::f32:
            return stored(k, Singles{std::bit_cast<float>(static_cast<uint32_t>(bits))});
        case Kind::f64:
            return stored(k, Doubles{std::bit_cast<double>(bits)});
        case Kind::integer:
        case Kind::rational:
            return stored(k, Numbers{Exact::parse(number)});
        default:
            return fixed_literal(k, bits);
        }
    });
}
namespace {
V make_literal(const char* x, uint64_t kind) {
    if (kind == 2)
        return byte_vector(x);
    if (kind)
        return stored(Kind::character, Characters{one_scalar(x)});
    return text(x);
}
} // namespace
HAP_ENTRY P hp_text(const char* x, uint64_t kind, P, Site) {
    // The address is a read-only COFF literal for the life of the program.
    // Different literal kinds can share that address. Like hp_number, a hit
    // lends a handle to this thread. Never evict a handle from a live frame.
    struct Literal {
        const char* address = nullptr;
        uint64_t kind = 0;
        V data;
    };
    thread_local std::array<Literal, 256> literals;
    const auto address = reinterpret_cast<uintptr_t>(x);
    const auto start = (address ^ (address >> 8) ^ (address >> 16) ^ kind) & 255;
    for (size_t i = 0; i < 4; ++i) {
        auto& slot = literals[(start + i) & 255];
        if (slot.address == x && slot.kind == kind)
            return &slot.data;
        if (slot.address)
            continue;
        if (strnlen(x, 65) > 64)
            break;
        slot.data = make_literal(x, kind);
        slot.kind = kind;
        slot.address = x;
        return &slot.data;
    }
    return keep(make_literal(x, kind));
}
HAP_ENTRY P hp_flag(uint64_t f, P, P, Site) {
    return &flag_literal(f != 0);
}
HAP_ENTRY P hp_unit(P, P, P, Site) {
    static const V value = unit();
    return &value;
}
HAP_ENTRY P hp_form(const char* name, P, P, Site s) {
    static const auto forms = [] {
        std::array<V, static_cast<size_t>(Kind::opaque) + 1> values;
        for (size_t i = 0; i < values.size(); ++i)
            values[i] = form(static_cast<Kind>(i));
        return values;
    }();
    return at(s, [&] { return &forms.at(static_cast<size_t>(kind_of(name))); });
}
HAP_ENTRY P hp_dimension(P base, P length, const char* info, Site s) {
    return result(s, [&] {
        if (!base->form)
            throw std::invalid_argument("dimensions require a form");
        std::string spec(info);
        const auto colon = spec.find(':');
        auto x = *base;
        x.shape.push_back({spec.substr(0, colon), length ? count(*length) : unknown,
                           colon == spec.npos ? "" : spec.substr(colon + 1)});
        validate(x.shape);
        return x;
    });
}
HAP_ENTRY P hp_extent(P input, size_t i, P, Site s) {
    return result(s, [&] {
        const auto n = input->shape.at(i).length;
        return n == unknown ? form(Kind::integer) : natural(n);
    });
}
HAP_ENTRY P hp_label(P data, P, const char* names, Site site) {
    return result(site, [&] {
        auto out = *data;
        std::string_view labels(names);
        for (auto& axis : out.shape) {
            if (labels.empty())
                throw std::invalid_argument("too few axis labels");
            auto end = labels.find(',');
            auto name = labels.substr(0, end);
            if (!axis.name.empty() && axis.name != name)
                throw std::invalid_argument("axis already has another name");
            axis.name = name;
            labels = end == labels.npos ? std::string_view{} : labels.substr(end + 1);
        }
        if (!labels.empty())
            throw std::invalid_argument("too many axis labels");
        validate(out.shape);
        return out;
    });
}
HAP_ENTRY P hp_push(P list, P item, P, Site) {
    if (!list)
        return keep(stored(Kind::any, Cells{*item}));
    // The builder is compiler-private, never an exposed user array.
    std::get<Cells>(list->payload->edit()).push_back(*item);
    return list;
}
HAP_ENTRY P hp_stack(P list, uint64_t strand, P, Site s) {
    return result(s, [&] {
        if (!list)
            return allocate(form(Kind::any), vector_shape(0));
        const auto& cells = list->get<Cells>();
        if (strand)
            for (auto& v : cells)
                if (!v.scalar())
                    throw std::invalid_argument("a strand needs scalar elements");
        return assemble(cells, vector_shape(cells.size()));
    });
}
HAP_ENTRY P hp_with(P x, P value, const char* name, Site site) {
    return result(site, [&] {
        Fields f;
        if (x && x->kind != Kind::unit)
            f = x->get<Fields>();
        f.insert_or_assign(name, *value);
        return record(std::move(f));
    });
}
HAP_ENTRY P hp_append_field(V* x, P value, const char* name, Site site) {
    // x is the last reference in generated code to an arena-owned
    // partial record. A closure or another value can still share it.
    if (!x || x == value || x->kind != Kind::record || x->payload.use_count() != 1)
        return hp_with(x, value, name, site);
    x->write<Fields>().insert_or_assign(name, *value);
    return x;
}
HAP_ENTRY P hp_record(P data, P, P, Site) {
    return keep(data ? complete_record(*data) : unit());
}
namespace {
template <class... Values> P small_record(const char* names, Site site, Values... values) {
    return result(site, [&] {
        Fields fields;
        bool pattern = true;
        for (const auto* value : {values...}) {
            const std::string_view name(names);
            fields.emplace_hint(fields.end(), name, *value);
            names += name.size() + 1;
            pattern &= value->form;
        }
        auto item = record(std::move(fields));
        item.form = pattern;
        return item;
    });
}
} // namespace
HAP_ENTRY P hp_fields_1(P a, P, Site names, Site site) {
    return small_record(names, site, a);
}
HAP_ENTRY P hp_fields_2(P a, P b, Site names, Site site) {
    return small_record(names, site, a, b);
}
HAP_ENTRY P hp_fields_3(P a, P b, Site names, Site site, P c) {
    return small_record(names, site, a, b, c);
}
HAP_ENTRY P hp_fields_4(P a, P b, Site names, Site site, P c, P d) {
    return small_record(names, site, a, b, c, d);
}
// Every source computation, including any observable effect, has
// already finished. Construct each unboxed field once in its destination.
HAP_ENTRY P hp_slot_record(const IntegerSlot* a, const IntegerSlot* b, Site names, Site site,
                           const IntegerSlot* c, const IntegerSlot* d) {
    return result(site, [&] {
        Fields fields;
        bool pattern = true;
        for (auto slot : {a, b, c, d}) {
            if (!slot)
                break;
            const std::string_view name(names);
            auto value = slot->field();
            pattern &= value.form;
            fields.emplace_hint(fields.end(), name, std::move(value));
            names += name.size() + 1;
        }
        auto item = record(std::move(fields));
        item.form = pattern;
        return item;
    });
}
HAP_ENTRY P hp_read_tag(P data, P, Site name, Site) {
    if (!data->scalar() || data->kind != Kind::record)
        return nullptr;
    const auto& fields = data->get<Fields>();
    if (fields.size() != 1 || fields.begin()->first != name)
        return nullptr;
    return &fields.begin()->second;
}

HAP_ENTRY P hp_field(P data, P, const char* name, Site s) {
    return result(s, [&] { return field(*data, name); });
}
HAP_ENTRY P hp_read_field(P data, P, Site name, Site site) {
    if (data->kind == Kind::record && data->scalar()) {
        const auto& fields = data->get<Fields>();
        const auto it = fields.find(name);
        if (it != fields.end())
            return &it->second;
    }
    return hp_field(data, nullptr, name, site);
}
// An immutable closure can retain a small contiguous array of values
// when all of its entries use the same verified lexical layout.
HAP_ENTRY P hp_slot(V* env, P value, Site, Site site, uint64_t layout) {
    const auto index = uint32_t(layout) - 1;
    if (!env)
        return result(site, [&] {
            Cells captures;
            captures.reserve(layout >> 32);
            captures.push_back(*value);
            return stored(Kind::any, std::move(captures));
        });
    if (env->kind != Kind::any || !env->writable())
        fault(site, "invalid capture builder");
    auto& cells = env->write<Cells>();
    if (cells.size() != index)
        fault(site, "inconsistent capture index");
    cells.push_back(*value);
    return env;
}
HAP_ENTRY P hp_capture(P env, P, Site name, Site site) {
    // The active equation keeps its immutable environment alive across
    // calls. A captured field has the same lifetime as the arguments.
    if (env && env->kind == Kind::record && env->scalar()) {
        const auto& fields = env->get<Fields>();
        auto found = fields.find(std::string_view(name));
        if (found != fields.end())
            return &found->second;
    }
    return hp_field(env, nullptr, name, site);
}
HAP_ENTRY P hp_type(P, P data, P, Site s) {
    return result(s, [&] { return describe_value(*data); });
}

// An untyped empty literal receives the requested element form. Both
// the asserting and the boolean operation must see the same candidate.
V form_candidate(P data, P spec) {
    if (!data->form && data->kind == Kind::any && !data->size() && data->shape.size() == spec->shape.size())
        return allocate(element_form(*spec), data->shape);
    return *data;
}

HAP_ENTRY P hp_check(P data, P spec, P, Site s) {
    return result(s, [&] {
        if (!spec->form)
            throw std::invalid_argument("expected a form after ∷");
        auto value = form_candidate(data, spec);
        check_form(value, *spec);
        return value;
    });
}
HAP_ENTRY P hp_accepts(P data, P spec, P, Site s) {
    return result(s, [&] {
        if (!spec->form)
            throw std::invalid_argument("expected a form after ⍰");
        Constraints seen;
        try {
            if (!data->form && data->kind == Kind::any && !data->size())
                return flag(conforms(form_candidate(data, spec), *spec, seen));
            return flag(conforms(*data, *spec, seen));
        } catch (const std::invalid_argument&) {
            // A repeated axis can disagree even when both ranks match.
            return flag(false);
        }
    });
}
HAP_ENTRY P hp_same(P a, P b, P, Site s) {
    return at(s, [&] { return &flag_literal(identical(*a, *b)); });
}
HAP_ENTRY P hp_different(P a, P b, P, Site s) {
    return at(s, [&] { return &flag_literal(!identical(*a, *b)); });
}
HAP_ENTRY uint64_t hp_same_guard(P a, P b, Site compare, Site) {
    return at(compare, [&] { return uint64_t(identical(*a, *b)); });
}
HAP_ENTRY uint64_t hp_different_guard(P a, P b, Site compare, Site) {
    return at(compare, [&] { return uint64_t(!identical(*a, *b)); });
}
HAP_ENTRY P hp_left(P a, P, P, Site) {
    return a;
}
HAP_ENTRY P hp_right(P, P b, P, Site) {
    return b;
}
// These fresh arena handles are past their last use. Release named
// axes and shape capacity with the payload, leaving the slot address
// stable until rewind. Results and scalar markers are still live.
HAP_ENTRY P hp_retire(P result, V* a, V* b, V* c) noexcept {
    for (auto* p : {a, b, c})
        if (p && p != result && p != &IntegerSlot::word32)
            *p = {};
    return result;
}
HAP_ENTRY uint64_t hp_guard(P x, P, P, Site site) {
    return at(site, [&] { return uint64_t(truth(*x)); });
}
HAP_ENTRY uint64_t hp_empty_guard(P, P data, uint64_t invert, Site site) {
    auto length = data->scalar() ? 1 : data->shape.front().length;
    if (length == unknown)
        return at(site, [&] { return uint64_t(truth(form(Kind::flag))); });
    return uint64_t((length == 0) != bool(invert));
}
HAP_ENTRY uint64_t hp_tagged(P x, P, const char* name, Site) {
    return has(*x, name) && x->get<Fields>().size() == 1;
}
HAP_ENTRY P hp_raise(P, P message, P, Site site) {
    fault(site, at(site, [&] { return string(*message); }));
}
HAP_ENTRY P hp_raise_text(P, const char* message, P, Site site) {
    fault(site, message);
}
HAP_ENTRY P hp_assert(P value, P, const char* expression, Site site) {
    if (!at(site, [&] { return truth(*value); }))
        fault(site, std::string("failed assertion  ") + expression);
    return value;
}
HAP_ENTRY P hp_expect_tag(P value, P, const char* name, Site s) {
    if (!hp_tagged(value, nullptr, name, s))
        fault(s, std::string("expected tag ") + name);
    return hp_field(value, nullptr, name, s);
}
HAP_ENTRY P hp_test(Native test, P env, const char* name, Site site) {
    Scope scope;
    arena.test = name;
    (void)test(environment(env), nullptr, nullptr, site);
    ++arena.passed;
    std::cout << "PASS  " << name << '\n';
    arena.test.clear();
    return nullptr;
}
} // namespace hap::rt

#include "transform/loops/terms.hpp"
#include <bit>
namespace hap::transform::loops {
namespace {
Type type_of(std::string_view type) {
    if (type == "ℤ")
        return Type::integer;
    if (type == "i32")
        return Type::i32;
    if (type == "i64")
        return Type::i64;
    if (type == "u8")
        return Type::u8;
    if (type == "flag")
        return Type::flag;
    throw Decline{};
}
} // namespace
V Analysis::as_scalar(V x, Type fallback) {
    if (is(x, Kind::input))
        return scalar(emit.scalar(x->input, fallback), fallback);
    require(is(x, Kind::scalar));
    return x;
}
V Analysis::as_array(V x, Type fallback) {
    if (is(x, Kind::input))
        return array(emit.array(x->input, fallback));
    require(is(x, Kind::array));
    return x;
}
V Analysis::expect(Node pattern, V x, unsigned level) {
    require(level <= 16);
    pattern = pattern.resolve();
    if (pattern.is("hp_record")) {
        require(is(x, Kind::record));
        unsigned count = 0;
        for (auto f = pattern[0]; f; f = f[0]) {
            require(f.is("hp_with"));
            auto member = x->field(f.label());
            auto normalized = expect(f[1], member, level + 1);
            if (normalized != member)
                *member = *normalized;
            ++count;
        }
        require(count == x->fields.size());
        return x;
    }
    if (pattern.is("hp_type")) {
        require(!pattern[0] && pattern[1].is("hp_flag") && is(x, Kind::scalar) && x->type == Type::flag);
        return x;
    }
    const bool ranked = pattern.is("hp_dimension");
    if (ranked) {
        require(pattern.label() == ":");
        if (pattern[1]) {
            auto length = pattern[1].integer();
            require(length && *length >= 0 && *length <= INT32_MAX && is(x, Kind::array));
            emit.same(x->ref, emit.constant(*length));
        }
        pattern = pattern[0].resolve();
    }
    require(pattern.is("hp_form"));
    auto type = type_of(pattern.op().args[0].text);
    if (is(x, Kind::input))
        x = ranked ? as_array(x, type) : as_scalar(x, type);
    require(x && x->type == type && (ranked ? vector(x) : is(x, Kind::scalar)));
    return x;
}
V Analysis::lexical(Node n, V env) {
    n = n.resolve();
    // Column layout is auxiliary information. Scalar record calls
    // invoke the same rule with the same environment.
    if (n.is("hp_column_rule"))
        n = n[0].resolve();
    if (n.is("hp_number") || n.is("hp_flag"))
        return instruction(n, {}, {}, {});
    if (n.is("hp_field") || n.id == 3)
        n = bound_function(n);
    auto verb = n.is("hp_function") || n.op().target.starts_with("hp_rule_");
    require(verb || n.is("hp_any") || n.is("hp_dimension") || n.is("hp_form") || n.is("hp_record"));
    auto x = term(verb ? Kind::verb : Kind::symbol);
    x->source = n;
    x->x = env;
    return x;
}
V Analysis::project(Node n, V value) {
    auto name = n.label();
    require(!name.empty() && value);
    if (is(value, Kind::input)) {
        require(value->input.field.empty());
        Input path{value->input.base, std::string(name)};
        accessed.push_back(path);
        return argument(std::move(path));
    }
    return value->field(name);
}

Ref Analysis::checked(Type type, Ref value) {
    if (type == Type::i32)
        return emit.unary(Code::narrow32, value);
    if (type == Type::u8)
        return emit.unary(Code::narrow8, value);
    return value;
}
V Analysis::arithmetic(std::string_view op, V a, V b) {
    require(a && b);
    a = as_scalar(a, is(b, Kind::scalar) ? b->type : Type::integer);
    b = as_scalar(b, a->type);
    auto type = a->type;
    require(type == b->type);
    auto x = a->ref, y = b->ref;
    if (op == "hp_div" || op == "hp_residue") {
        require(type == Type::integer);
        if (op == "hp_residue")
            return scalar(emit.binary(Code::residue, y, x));
        // A ratio is usable here only under a floor. A zero denominator
        // or a negative argument re-enters the exact-arithmetic path.
        return term(Kind::ratio, emit.binary(Code::quotient, x, y));
    }
    Code operation;
    if (op == "hp_add")
        operation = Code::add;
    else if (op == "hp_sub")
        operation = Code::sub;
    else if (op == "hp_mul")
        operation = Code::mul;
    else if (op == "hp_min")
        operation = Code::minimum;
    else if (op == "hp_max")
        operation = Code::maximum;
    else if (op == "hp_equal")
        operation = Code::equal;
    else if (op == "hp_ne")
        operation = Code::ne;
    else if (op == "hp_lt")
        operation = Code::lt;
    else if (op == "hp_le")
        operation = Code::le;
    else if (op == "hp_gt")
        operation = Code::gt;
    else if (op == "hp_ge")
        operation = Code::ge;
    else if (op == "hp_and")
        operation = Code::bit_and;
    else if (op == "hp_or")
        operation = Code::bit_or;
    else
        throw Decline{};
    if (operation >= Code::equal) {
        require(type != Type::flag || operation == Code::equal || operation == Code::ne);
        return scalar(emit.cmp(operation, x, y), Type::flag);
    }
    require((operation == Code::bit_and || operation == Code::bit_or) == (type == Type::flag));
    auto result = emit.binary(operation, x, y);
    if (operation == Code::mul || operation == Code::add || operation == Code::sub)
        result = checked(type, result);
    return scalar(result, type);
}
V Analysis::instruction(Node n, V a, V b, V c) {
    auto& op = n.op().target;
    if (op == "hp_field")
        return project(n, a);
    if (op == "hp_with" || op == "hp_union") {
        require(b && (!a || is(a, Kind::record)));
        auto fields = term(Kind::record);
        if (a)
            fields->fields = a->fields;
        if (op == "hp_with") {
            require(!n.label().empty());
            fields->fields.insert_or_assign(std::string(n.label()), b);
        } else {
            require(a && is(b, Kind::record));
            for (auto& [key, v] : b->fields)
                fields->fields.insert_or_assign(key, v);
        }
        require(fields->fields.size() <= 64);
        return fields;
    }
    if (op == "hp_record") {
        require(is(a, Kind::record));
        return a;
    }
    if (op == "hp_call")
        return invoke(a, b, c);
    if (op == "hp_self")
        return term(Kind::self);
    if (op == "hp_function" || op.starts_with("hp_rule_"))
        return lexical(n, b);
    if (op == "hp_form" || op == "hp_any")
        return lexical(n);
    if (op == "hp_dimension") {
        require(!b && n.label() == ":" && is(a, Kind::symbol) && a->source.is("hp_form"));
        return lexical(n);
    }
    if (op == "hp_check")
        return expect(n[1], a);
    if (op == "hp_guard") {
        a = as_scalar(a, Type::flag);
        require(a->type == Type::flag);
        return a;
    }
    if (op == "hp_number") {
        if (auto k = n.integer())
            return scalar(emit.constant(*k));
        auto type = type_of(n.label());
        auto bits = n.op().args[0].bits;
        int64_t value = std::bit_cast<int64_t>(bits);
        if (type == Type::i32)
            value = std::bit_cast<int32_t>(uint32_t(bits));
        else if (type == Type::u8)
            value = uint8_t(bits);
        else
            require(type == Type::i64);
        return scalar(emit.constant(value), type);
    }
    if (op == "hp_flag")
        return scalar(emit.constant(bool(n.op().args[0].bits)), Type::flag);
    if (op == "hp_update_at")
        return update(b, a, c);
    if (op == "hp_join" && n.label().empty() && is(a, Kind::array))
        return extend(a, b);
    if (op == "hp_repeat" || (op == "hp_text" && n.op().args[1].bits == 2) ||
        (op == "hp_array_literal" && n.label() == "u8"))
        return initial(n, a, b);
    if (op == "hp_represent")
        return cast(n, a, b);
    if (op == "hp_member" && n.label().empty() && is(a, Kind::array) && a->type == Type::u8 &&
        is(b, Kind::constants) && b->type == Type::u8) {
        auto mask = term(Kind::predicate, a->ref, Type::flag);
        mask->source = n;
        mask->x = a;
        mask->y = b;
        return mask;
    }
    if (op == "hp_floor" && !a && is(b, Kind::ratio)) {
        if (b->x)
            return columns(n, a, b);
        return scalar(b->ref);
    }
    if ((op == "hp_mul" || op == "hp_add" || op == "hp_div" || op == "hp_sub") &&
        ((is(a, Kind::array) && a->type == Type::integer) ||
         (is(b, Kind::array) && b->type == Type::integer)))
        return columns(n, a, b);
    if (op == "hp_widen" && !a) {
        if (is(b, Kind::input))
            b = as_array(b, input_type);
        require((is(b, Kind::scalar) || is(b, Kind::array)) && b->type != Type::flag &&
                b->type != Type::integer);
        auto wide = std::make_shared<Term>(*b);
        wide->type = Type::integer;
        return wide;
    }
    if (op == "hp_not" && !a) {
        b = as_scalar(b, Type::flag);
        require(b->type == Type::flag);
        return scalar(emit.cmp(Code::equal, b->ref, emit.constant(0)), Type::flag);
    }
    if ((a && b && !c && n.label().empty()) && (is(a, Kind::scalar) || is(a, Kind::input)) &&
        (is(b, Kind::scalar) || is(b, Kind::input)) && op != "hp_select" && op != "hp_range" &&
        op != "hp_take" && op != "hp_drop")
        return arithmetic(op, a, b);
    if (op == "hp_text" || op == "hp_push" || op == "hp_stack" || op == "hp_join_shown" ||
        op == "hp_text_join" || op == "hp_join" || op == "hp_pack_bytes")
        return table(n, a, b, c);
    return sequence(n, a, b, c);
}
} // namespace hap::transform::loops

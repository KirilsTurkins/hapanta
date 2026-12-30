#include "storage/grammar.hpp"

namespace hap::rt::lib::db::local {
Expression Expression::literal(Value value) {
    Expression result;
    result.value = std::move(value);
    return result;
}
Expression Expression::column(std::string name) {
    Expression result(Op::column);
    result.name = std::move(name);
    return result;
}
void Expression::bind(const Labels& fields, const Row& arguments, bool allow_excluded) {
    if (op == Op::argument) {
        check(position < arguments.size(), "bindingFailed");
        op = Op::literal;
        value = arguments[position];
        return;
    }
    if (op == Op::column) {
        bool prior = false;
        for (size_t i = 0; i < fields.size(); ++i) {
            if (fields[i].name != name ||
                (!source.empty() && source != fields[i].source && !(allow_excluded && source == "excluded")))
                continue;
            check(!prior, "ambiguousColumn");
            position = i;
            prior = true;
        }
        check(prior, "unknownColumn");
        return;
    }
    check(op != Op::aggregate && op != Op::all, "unsupported");
    for (auto& arg : args)
        arg.bind(fields, arguments, allow_excluded);
}
Value Expression::evaluate(const Row& values, const Row* excluded) const {
    if (op == Op::literal)
        return value;
    if (op == Op::column)
        return excluded && source == "excluded" ? excluded->at(position) : values.at(position);
    check(!args.empty(), "unsupported");
    auto eval = [&](size_t i) { return args.at(i).evaluate(values, excluded); };
    auto flag = [](bool yes) { return Value{int64_t(yes)}; };
    auto a = eval(0);
    if (op == Op::empty)
        return flag(null(a));
    if (op == Op::present)
        return flag(!null(a));
    // SQL boolean operators keep three-valued logic until the outer
    // filter. Only true selects a row. Null never equals another null.
    if (op == Op::conjunction || op == Op::disjunction) {
        bool match = op == Op::disjunction;
        if (!null(a) && (number(a) != 0) == match)
            return flag(match);
        auto b = eval(1);
        if (!null(b) && (number(b) != 0) == match)
            return flag(match);
        if (null(a) || null(b))
            return {};
        return flag(!match);
    }
    if (null(a))
        return {};
    if (op == Op::logical_not)
        return flag(number(a) == 0);
    if (op == Op::negate)
        return arithmetic(int64_t{}, a, '-');
    if (op == Op::in) {
        bool has_null = false;
        for (size_t i = 1; i < args.size(); ++i) {
            auto item = eval(i);
            if (null(item))
                has_null = true;
            else if (!compare(a, item))
                return flag(true);
        }
        return has_null ? Value{} : flag(false);
    }
    auto b = eval(1);
    if (op == Op::range) {
        auto c = eval(2);
        if ((!null(b) && compare(a, b) < 0) || (!null(c) && compare(a, c) > 0))
            return flag(false);
        return (null(b) || null(c)) ? Value{} : flag(true);
    }
    if (null(b))
        return {};
    switch (op) {
    case Op::add:
        return arithmetic(a, b, '+');
    case Op::subtract:
        return arithmetic(a, b, '-');
    case Op::multiply:
        return arithmetic(a, b, '*');
    case Op::divide:
        return arithmetic(a, b, '/');
    case Op::equal:
        return flag(compare(a, b) == 0);
    case Op::different:
        return flag(compare(a, b) != 0);
    case Op::less:
        return flag(compare(a, b) < 0);
    case Op::greater:
        return flag(compare(a, b) > 0);
    case Op::at_most:
        return flag(compare(a, b) <= 0);
    case Op::at_least:
        return flag(compare(a, b) >= 0);
    default:
        throw Error("unsupported");
    }
}
bool Expression::test(const Row& values) const {
    auto result = evaluate(values);
    return !null(result) && number(result) != 0;
}
} // namespace hap::rt::lib::db::local

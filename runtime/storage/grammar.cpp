#include "storage/grammar.hpp"
#include "standard/data/unicode.hpp"

#include "common/decimal.hpp"
#include <cmath>

namespace hap::rt::lib::db::local {
namespace {
using View = std::string_view;
enum class Lex { word, identifier, string, number, symbol, end };
struct Parser {
    Statement plan;
    View source;
    size_t position = 0, depth = 0, operations = 0;
    std::string token;
    Lex kind = Lex::end;

    explicit Parser(View s) : source(s) {
        scan();
    }
    void scan() {
        token.clear();
        auto start = source.find_first_not_of(" \n\t\r", position);
        if (start == source.npos) {
            kind = Lex::end;
            return;
        }
        position = start + 1;
        char c = source[start];
        if (c == '"' || c == '\'') {
            kind = c == '"' ? Lex::identifier : Lex::string;
            for (;;) {
                auto i = source.find(c, position);
                check(i != source.npos);
                token.append(source.substr(position, i - position));
                position = i + 1;
                if (position == source.size() || source[position] != c)
                    break;
                ++position;
                token += c;
            }
            return;
        }
        if (ascii_letter(c) || c == '_') {
            kind = Lex::word;
            while (position < source.size()) {
                auto d = source[position];
                if (!ascii_letter(d) && !ascii_digit(d) && d != '_')
                    break;
                ++position;
            }
            token = lower_ascii(std::string(source.substr(start, position - start)));
            return;
        }
        if (ascii_digit(c)) {
            kind = Lex::number;
            auto digits = [&] {
                auto first = position;
                while (position < source.size() && ascii_digit(source[position]))
                    ++position;
                check(position > first);
            };
            position = start;
            digits();
            if (position < source.size() && source[position] == '.') {
                ++position;
                digits();
            }
            if (position < source.size() && (source[position] == 'e' || source[position] == 'E')) {
                ++position;
                if (position < source.size() && (source[position] == '-' || source[position] == '+'))
                    ++position;
                digits();
            }
            token = source.substr(start, position - start);
            return;
        }
        kind = Lex::symbol;
        auto pair = source.substr(start, 2);
        if (pair == "<>" || pair == "<=" || pair == ">=" || pair == "!=")
            ++position;
        token = source.substr(start, position - start);
    }
    bool at(View s) const {
        return (kind == Lex::symbol || kind == Lex::word) && token == s;
    }
    bool accept(View word) {
        if (!at(word))
            return false;
        scan();
        return true;
    }
    void require_token(View word) {
        check(accept(word));
    }
    std::string take() {
        auto result = std::move(token);
        scan();
        return result;
    }
    std::string name() {
        check((kind == Lex::word || kind == Lex::identifier) && !token.empty() && token.size() <= 255);
        return take();
    }
    Strings names() {
        Strings result;
        require_token("(");
        do {
            check(result.size() < 1024, "limit");
            result.push_back(name());
        } while (accept(","));
        require_token(")");
        return result;
    }
    std::vector<Expression> tuple() {
        std::vector<Expression> result;
        require_token("(");
        do {
            check(result.size() < 1024, "limit");
            result.push_back(expression());
        } while (accept(","));
        require_token(")");
        return result;
    }
    Expression numeric(bool negative) {
        auto value = take();
        if (negative)
            value.insert(value.begin(), '-');
        if (value.find_first_of(".eE") != value.npos) {
            double x{};
            check(parse_decimal(value, x), "overflow");
            return Expression::literal(x);
        }
        int64_t n{};
        check(parse_decimal(value, n), "overflow");
        return Expression::literal(n);
    }
    Expression primary() {
        if (accept("(")) {
            auto result = expression();
            require_token(")");
            return result;
        }
        if (accept("?")) {
            Expression arg(Op::argument);
            arg.position = plan.parameters++;
            return arg;
        }
        if (accept("null"))
            return {};
        if (accept("true"))
            return Expression::literal(int64_t{1});
        if (accept("false"))
            return Expression::literal(int64_t{0});
        if (kind == Lex::number)
            return numeric(false);
        if (kind == Lex::string)
            return Expression::literal(take());
        if (accept("+"))
            return expression(6);
        if (at("-") || at("not")) {
            bool negative = take() == "-";
            if (negative && kind == Lex::number)
                return numeric(true);
            Expression result(negative ? Op::negate : Op::logical_not);
            result.args.push_back(expression(negative ? 6 : 3));
            return result;
        }
        auto first = name();
        if (accept("(")) {
            check(first == "count" || first == "min" || first == "max" || first == "sum" || first == "avg",
                  "unsupported");
            Expression result(Op::aggregate);
            result.name = first;
            if (first == "count" && accept("*"))
                result.args.emplace_back(Op::all);
            else
                result.args.push_back(expression());
            require_token(")");
            return result;
        }
        if (!accept("."))
            return Expression::column(std::move(first));
        auto result = Expression::column(name());
        result.source = first;
        return result;
    }
    Expression expression(unsigned minimum = 1) {
        check(++depth <= 48 && ++operations <= 8192, "limit");
        auto left = primary();
        struct Operator {
            View text;
            unsigned rank;
            Op op;
        };
        static constexpr Operator ops[] = {
            {"or", 1, Op::disjunction}, {"and", 2, Op::conjunction}, {"=", 3, Op::equal},
            {"<>", 3, Op::different},   {"!=", 3, Op::different},    {"<", 3, Op::less},
            {">", 3, Op::greater},      {"<=", 3, Op::at_most},      {">=", 3, Op::at_least},
            {"between", 3, Op::range},  {"in", 3, Op::in},           {"is", 3, Op::empty},
            {"+", 4, Op::add},          {"-", 4, Op::subtract},      {"*", 5, Op::multiply},
            {"/", 5, Op::divide}};
        for (size_t count = 0;; ++count) {
            auto found = std::find_if(std::begin(ops), std::end(ops), [&](auto& op) { return at(op.text); });
            if (found == std::end(ops) || found->rank < minimum)
                break;
            check(count < 128, "limit");
            scan();
            Expression result(found->op);
            result.args.push_back(std::move(left));
            if (found->op == Op::empty) {
                if (accept("not"))
                    result.op = Op::present;
                require_token("null");
            } else if (found->op == Op::in) {
                for (auto& item : tuple())
                    result.args.push_back(std::move(item));
            } else {
                result.args.push_back(expression(found->rank + 1));
                if (found->op == Op::range) {
                    require_token("and");
                    result.args.push_back(expression(found->rank + 1));
                }
            }
            left = std::move(result);
        }
        --depth;
        return left;
    }
    void foreign(Strings fields) {
        require_token("references");
        Reference relation;
        relation.fields = std::move(fields);
        relation.parent = name();
        relation.target = names();
        if (accept("on")) {
            require_token("delete");
            if (accept("cascade"))
                relation.cascade = true;
            else
                require_token("restrict");
        }
        plan.layout.relations.push_back(std::move(relation));
    }
    void constraint(Strings fields, bool primary) {
        auto& keys = plan.layout.keys;
        keys.push_back({"#" + std::to_string(keys.size()), std::move(fields), true, primary});
    }
    void column() {
        Column field;
        field.name = name();
        if (accept("bigint") || accept("int") || accept("integer") || accept("boolean"))
            field.type = Type::integer;
        else if (accept("text"))
            field.type = Type::text;
        else if (accept("real") || accept("float"))
            field.type = Type::real;
        else if (accept("double")) {
            accept("precision");
            field.type = Type::real;
        } else if (accept("blob") || accept("bytea"))
            field.type = Type::bytes;
        else
            throw Error("unsupportedType");
        for (;;) {
            if (accept("not")) {
                require_token("null");
                field.required = true;
            } else if (accept("primary")) {
                require_token("key");
                constraint({field.name}, true);
            } else if (accept("unique"))
                constraint({field.name}, false);
            else if (at("references"))
                foreign({field.name});
            else if (!accept("null"))
                break;
        }
        plan.layout.columns.push_back(std::move(field));
    }
    void create() {
        if (accept("table")) {
            plan.command = Command::create;
            if (accept("if")) {
                require_token("not");
                require_token("exists");
                plan.conditional = true;
            }
            plan.layout.name = name();
            require_token("(");
            auto& layout = plan.layout;
            do {
                check(layout.keys.size() + layout.columns.size() + layout.relations.size() < 1024, "limit");
                if (accept("primary")) {
                    require_token("key");
                    constraint(names(), true);
                } else if (accept("unique"))
                    constraint(names(), false);
                else if (accept("foreign")) {
                    require_token("key");
                    foreign(names());
                } else
                    column();
            } while (accept(","));
            require_token(")");
            layout.validate();
        } else {
            plan.command = Command::index;
            plan.key.unique = accept("unique");
            require_token("index");
            plan.key.name = name();
            check(!plan.key.name.starts_with("#"));
            require_token("on");
            plan.name = name();
            plan.key.names = names();
        }
    }
    void assignments() {
        require_token("set");
        do {
            check(plan.assignments.size() < 1024, "limit");
            auto field = name();
            require_token("=");
            plan.assignments.push_back({expression(), field});
        } while (accept(","));
    }
    void values() {
        do {
            check(plan.tuples.size() < 4096, "limit");
            plan.tuples.push_back(tuple());
            check(plan.tuples.front().size() == plan.tuples.back().size());
        } while (accept(","));
    }
    void insert() {
        plan.command = Command::insert;
        require_token("into");
        plan.name = name();
        if (at("("))
            plan.fields = names();
        require_token("values");
        values();
        if (accept("on")) {
            require_token("conflict");
            plan.conflict = names();
            require_token("do");
            if (!accept("nothing")) {
                require_token("update");
                assignments();
            }
        }
    }
    void source_table(bool join, bool outer = false) {
        check(plan.from.size() < 8, "limit");
        Source relation;
        relation.name = name();
        relation.alias = accept("as") ? name() : relation.name;
        relation.outer = outer;
        if (join) {
            require_token("on");
            relation.filter = expression();
        }
        plan.from.push_back(std::move(relation));
    }
    void select() {
        plan.command = Command::select;
        plan.distinct = accept("distinct");
        do {
            check(plan.projection.size() < 1024, "limit");
            auto value = accept("*") ? Expression(Op::all) : expression();
            auto label = accept("as") ? name() : value.name;
            plan.projection.push_back({std::move(value), std::move(label)});
        } while (accept(","));
        if (accept("from")) {
            source_table(false);
            while (at("join") || at("inner") || at("left")) {
                bool outer = accept("left");
                if (outer)
                    accept("outer");
                else
                    accept("inner");
                require_token("join");
                source_table(true, outer);
            }
        }
        if (accept("where"))
            plan.filter = expression();
        if (accept("group")) {
            require_token("by");
            do {
                plan.group.push_back(expression());
            } while (accept(","));
        }
        if (accept("order")) {
            require_token("by");
            do {
                auto value = expression();
                bool desc = accept("desc");
                if (!desc)
                    accept("asc");
                plan.order.push_back({std::move(value), desc});
            } while (accept(","));
        }
        if (accept("limit"))
            plan.limit = expression();
        if (accept("offset"))
            plan.offset = expression();
    }
    Statement parse() {
        if (accept("begin")) {
            if (!accept("exclusive"))
                require_token("immediate");
            plan.command = Command::begin;
        } else if (accept("commit"))
            plan.command = Command::commit;
        else if (accept("rollback"))
            plan.command = Command::rollback;
        else if (accept("create"))
            create();
        else if (accept("drop")) {
            if (accept("table"))
                plan.command = Command::drop_table;
            else {
                require_token("index");
                plan.command = Command::drop_index;
            }
            if (accept("if")) {
                require_token("exists");
                plan.conditional = true;
            }
            plan.name = name();
        } else if (accept("insert"))
            insert();
        else if (accept("update")) {
            plan.command = Command::update;
            plan.name = name();
            assignments();
            if (accept("where"))
                plan.filter = expression();
        } else if (accept("delete")) {
            plan.command = Command::remove;
            require_token("from");
            plan.name = name();
            if (accept("where"))
                plan.filter = expression();
        } else if (accept("values")) {
            plan.command = Command::values;
            values();
        } else if (accept("select"))
            select();
        else
            throw Error("unsupported");
        if (accept(";"))
            check(kind == Lex::end, "denied");
        check(kind == Lex::end, "unsupported");
        return std::move(plan);
    }
};
} // namespace
Statement parse(std::string_view sql) {
    return Parser(sql).parse();
}
} // namespace hap::rt::lib::db::local

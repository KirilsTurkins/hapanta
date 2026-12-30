#pragma once
#include "storage/catalog.hpp"

namespace hap::rt::lib::db::local {
struct Label {
    std::string source, name;
};
using Labels = std::vector<Label>;
enum class Op {
    literal,
    column,
    argument,
    all,
    aggregate,
    negate,
    logical_not,
    add,
    subtract,
    multiply,
    divide,
    equal,
    different,
    less,
    greater,
    at_most,
    at_least,
    empty,
    present,
    range,
    in,
    conjunction,
    disjunction
};
struct Expression {
    Op op = Op::literal;
    std::string source, name;
    size_t position = 0;
    Value value;
    std::vector<Expression> args;
    Expression() = default;
    explicit Expression(Op kind) : op(kind) {}
    static Expression literal(Value value);
    static Expression column(std::string name);
    void bind(const Labels& fields, const Row& arguments, bool allow_excluded = false);
    Value evaluate(const Row& values, const Row* excluded = nullptr) const;
    bool test(const Row& values) const;
};
struct Source {
    std::string name, alias;
    bool outer = false;
    Expression filter;
};
struct Selection {
    Expression value;
    std::string label;
};
struct Sort {
    Expression key;
    bool descending = false;
};
enum class Command {
    begin,
    commit,
    rollback,
    create,
    index,
    drop_table,
    drop_index,
    insert,
    remove,
    update,
    select,
    values
};
struct Statement {
    Command command{};
    size_t parameters = 0;
    std::string name;
    bool conditional = false, distinct = false;
    Layout layout;
    Key key;
    Strings fields, conflict;
    std::vector<std::vector<Expression>> tuples;
    std::vector<Selection> assignments, projection;
    std::vector<Source> from;
    std::vector<Expression> group;
    std::vector<Sort> order;
    Expression filter = Expression::literal(int64_t{1});
    Expression limit = Expression::literal(INT64_MAX), offset = Expression::literal(int64_t{});
    bool read() const {
        return command == Command::select || command == Command::values;
    }
};
Statement parse(std::string_view sql);
std::unique_ptr<Cursor> evaluate(Catalog&, Statement, const Row&);
} // namespace hap::rt::lib::db::local

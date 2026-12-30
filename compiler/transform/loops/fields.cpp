#include "transform/loops/fields.hpp"

namespace hap::transform::loops::fields {
using forms::Column;
void Projection::encoded(Node call, const Scope& scope) {
    require(call.is("hp_call") && !call[1]);
    auto rule = call[0].resolve();
    signature(rule, false, true,
              [](Node pattern, bool) { require(forms::shape(pattern) == Column{Type::u8, -1}); });
    reader = &graph.callee(rule);
    expressions = forms::fields(expression(*reader));
    require(expressions.size() == schema.size());
    bytes = emit.array(formal(call[2], scope), Type::u8);
    for (auto& step : reader->fn->code)
        if (step.target == "hp_iota") {
            auto range = (*reader)[step.result];
            auto ratio = pair(plain(plain(range, "hp_iota"), "hp_floor"), "hp_div");
            auto width = ratio[1].integer();
            require(width && *width > 0 && *width <= 4096 && plain(ratio[0], "hp_length") == (*reader)[3]);
            require(!stride || stride == *width);
            stride = unsigned(*width);
        }
    require(stride != 0);
    count = emit.binary(Code::quotient, bytes.size, emit.constant(stride));
}
Ref Projection::prepare(Node input, const Scope& root, const Schema& types) {
    schema = types;
    if (input.is("hp_call")) {
        encoded(input, root);
    } else {
        require(input == root[3] && root.constructor.is("hp_rule_c") &&
                forms::schema(root.constructor[2]) == schema);
        for (auto& [key, form] : schema) {
            require(form.length == -1);
            auto data = emit.array({3, key}, form.type);
            if (count)
                emit.same(count, data.size);
            columns.emplace(key, data);
            count = data.size;
        }
    }
    require(count);
    return count;
}
int64_t Projection::offset(Node n, int64_t argument, unsigned depth) {
    require(++steps <= 2048 && depth < 32);
    if (auto k = n.integer()) {
        require(*k >= 0 && *k <= 4096);
        return *k;
    }
    if (n.id == 3 && n.scope != reader) {
        require(argument >= 0);
        return argument;
    }
    pair(n, "hp_add");
    auto sum = offset(n[0], argument, depth + 1) + offset(n[1], argument, depth + 1);
    require(sum <= 4096);
    return sum;
}
Projection::Cell Projection::decode(Node n, int64_t argument, unsigned depth) {
    require(++steps <= 2048 && depth < 32);
    if (n.is("hp_call")) {
        require(!n[1]);
        auto function = n[0].resolve();
        pure(function, false);
        auto k = offset(n[2], argument, depth + 1);
        return decode(expression(graph.callee(function)), k, depth + 1);
    }
    if (n.is("hp_number")) {
        auto t = forms::type(n.label());
        return {t, emit.constant(forms::number(n, t)), false};
    }
    if (n.is("hp_select")) {
        pair(n, "hp_select");
        require(n[0].resolve() == (*reader)[3]);
        int64_t k = 0;
        auto at = n[1];
        if (at.is("hp_add")) {
            pair(at, "hp_add");
            k = offset(at[1], argument, depth + 1);
            at = at[0];
        }
        auto scaled = pair(at.resolve(), "hp_mul");
        require(k < stride && scaled[0].integer() == stride);
        auto ratio = pair(plain(plain(scaled[1], "hp_iota"), "hp_floor"), "hp_div");
        require(plain(ratio[0], "hp_length") == (*reader)[3] && ratio[1].integer() == stride);
        return {Type::u8, emit.read(bytes, emit.add(base, emit.constant(k))), true};
    }
    if (n.is("hp_field")) {
        auto cast = forms::packed(n);
        auto target = forms::shape(cast[0]);
        auto x = decode(cast[1], argument, depth + 1);
        require(target.length == 0 && (target.type == Type::i32 || target.type == Type::i64));
        if (target.type == Type::i32 && x.type != Type::u8)
            x.value = emit.unary(Code::narrow32, x.value);
        return {target.type, x.value, x.varying};
    }
    require(n.is("hp_add") || n.is("hp_sub") || n.is("hp_mul"));
    require(n.label().empty());
    auto left = decode(n[0], argument, depth + 1);
    auto right = decode(n[1], argument, depth + 1);
    require(left.type == right.type);
    auto op = n.is("hp_add") ? Code::add : n.is("hp_mul") ? Code::mul : Code::sub;
    auto word = emit.binary(op, left.value, right.value);
    if (left.type == Type::u8)
        word = emit.unary(Code::narrow8, word);
    if (left.type == Type::i32)
        word = emit.unary(Code::narrow32, word);
    return {left.type, word, left.varying || right.varying};
}
Row Projection::read(Ref i) {
    Row row;
    if (reader) {
        base = emit.mul(i, emit.constant(stride));
        for (auto& [key, n] : expressions) {
            auto x = decode(n, -1, 0);
            require(x.varying && forms::get(schema, key) == Column{x.type, -1});
            row.emplace(key, x.value);
        }
    } else {
        for (auto& [key, col] : columns)
            row.emplace(key, emit.read(col, i));
    }
    return row;
}
} // namespace hap::transform::loops::fields

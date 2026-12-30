#include "transform/loops/frames.hpp"

namespace hap::transform::loops::frames {
Codec encoder(const ProgramGraph& graph, Node rule) {
    require(rule.is("hp_rule_c"));
    auto form = shape(rule[2]);
    require(form.type == Type::u8 && form.length > 0 && form.length <= 255);
    auto& body = graph.callee(rule);
    auto [test, raw, pairs] = choice(body);
    pair(test, "hp_ge");
    auto cap = test[1].integer();
    require(cap && *cap >= 1 && *cap <= form.length / 2 + 1);
    auto first = pair(plain(test[0], "hp_length"), "hp_join");
    require(singleton(first[0], Type::integer));
    auto diff = pair(plain(add(first[1], 1), "hp_where"), "hp_ne");
    auto before = pair(diff[0], "hp_drop"), after = pair(diff[1], "hp_drop");
    require(before[0].integer() == -1 && after[0].integer() == 1 && before[1] == body[3] &&
            after[1] == body[3]);
    pair(raw, "hp_join");
    require(singleton(raw[0], Type::u8) && raw[1] == body[3]);

    pair(pairs, "hp_join");
    require(packed(single(pairs[0]), Type::u8) == test[0]);
    auto matrix = pair(plain(plain(pairs[1], "hp_ravel"), "hp_transpose"), "hp_reshape");
    auto dimensions = strand(matrix[0]);
    require(dimensions.size() == 2 && dimensions[0].integer() == 2 && dimensions[1] == test[0]);
    auto columns = pair(matrix[1], "hp_join");
    auto values = pair(columns[1], "hp_select");
    require(values[0] == body[3] && values[1] == first);
    auto length = pair(packed(columns[0], Type::u8), "hp_sub");
    auto rest = pair(length[0], "hp_drop");
    auto ends = pair(rest[1], "hp_join");
    require(length[1] == first && rest[0].integer() == 1 && ends[0] == first &&
            singleton(ends[1], Type::integer, uint64_t(form.length)));
    return {unsigned(form.length), unsigned(*cap)};
}

Cursor decoder(const ProgramGraph& graph, Node rule) {
    pure(rule, true);
    auto& body = graph.callee(rule);
    auto [test, raw, encoded] = choice(body);
    pair(test, "hp_equal");
    auto count = test[0], start = body[3], source = body[2];
    auto first = pair(plain(count, "hp_widen"), "hp_select");
    require(test[1].integer() == 0 && first[0] == source && first[1] == start);
    Cursor cursor;
    auto direct = forms::fields(raw), pairs = forms::fields(encoded);
    require(direct.size() == 2 && pairs.size() == 2);
    for (auto& [key, v] : direct) {
        if (v.is("hp_add")) {
            auto offset = v[1].integer();
            require(offset && *offset >= 2 && *offset <= 256 && v[0] == start && v.label().empty());
            cursor.width = unsigned(*offset - 1);
            cursor.position = key;
        } else
            cursor.bytes = key;
    }
    auto block = pair(get(direct, cursor.bytes), "hp_select");
    auto range = pair(block[1], "hp_range");
    require(cursor.width && block[0] == source && add(range[0], 1) == start &&
            add(range[1], cursor.width + 1) == start);

    auto extent = [&](Node n) {
        pair(n, "hp_add");
        require(n[0] == start);
        return scaled(add(n[1], 1), 2);
    };
    require(extent(get(pairs, cursor.position)) == count);
    auto repeat = pair(get(pairs, cursor.bytes), "hp_repeat");
    auto lengths = pair(plain(repeat[0], "hp_widen"), "hp_select");
    auto symbols = pair(repeat[1], "hp_select");
    require(lengths[0] == source && symbols[0] == source && add(symbols[1], 1) == lengths[1] &&
            plain(extent(lengths[1]), "hp_iota") == count);
    cursor.schema = {{cursor.bytes, {Type::u8, -1}}, {cursor.position, {Type::integer, 0}}};
    return cursor;
}

LoopPlan analyze(const ProgramGraph& graph, const Scope& root) {
    auto nodes = choice(root);
    Builder emit;
    if (nodes.yes.is("hp_join")) {
        auto c = encoder(graph, root.constructor);
        auto input = emit.array({3, {}}, Type::u8);
        emit.same(input.size, emit.constant(c.width));
        auto target = emit.space(Type::u8, c.width + 1);
        auto zero = emit.constant(0);
        auto size = emit.span(c.operation(), input, target, zero, zero);
        emit.vector_result(target, size);
        auto plan = emit.finish();
        plan.description = "bounded run encoder";
        return plan;
    }
    if (nodes.yes.is("hp_record")) {
        auto cursor = decoder(graph, root.constructor);
        auto data = emit.array({2, {}}, Type::u8);
        auto start = emit.scalar({3, {}});
        auto target = emit.space(Type::u8, cursor.width + 31);
        auto op = Codec{cursor.width, 1}.operation(true);
        auto next = emit.span(op, data, target, start, emit.constant(0));
        emit.vector_result(target, emit.constant(cursor.width), cursor.bytes);
        emit.result(Type::integer, next, cursor.position);
        auto plan = emit.finish();
        plan.description = "bounded run decoder";
        return plan;
    }
    return stream(graph, root, nodes);
}
} // namespace hap::transform::loops::frames

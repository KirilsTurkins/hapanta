#include "transform/loops/groups.hpp"

namespace hap::transform::loops::groups {
using namespace forms;
Span Layout::add(const std::string& field, Type kind, unsigned length) {
    auto slots = std::max(1u, length);
    auto column = Span{width, slots, kind};
    require(schema.emplace(field, Column{kind, int(length)}).second);
    cells.emplace(field, column);
    width += slots;
    return column;
}

namespace {
struct Grouping {
    Builder& emit;
    const ProgramGraph& graph;
    const Scope& body;
    const Schema& types;
    const fields::Row& row;
    Layout& layout;
    Type outer;
    std::string key;
    std::vector<Contribution> effects;
    Ref field(Node n, Type kind) const {
        auto name = member(n, body[2]);
        require(get(types, name) == Column{kind, -1});
        return get(row, name);
    }
    // Split out the shared equality on the mapped value. The other
    // conjuncts remain per-row predicates. A missing row contributes
    // nothing to every consumer of that masked column.
    Ref comparison(Node n, Node mask = {}) {
        require(n.is("hp_equal") || n.is("hp_ne"));
        require(n.label().empty());
        auto x = n[0];
        if (mask) {
            pair(x, "hp_select");
            require(x[1] == mask);
            x = x[0];
        }
        auto t = get(types, member(x, body[2])).type;
        auto k = number(n[1], t);
        return emit.cmp(n.is("hp_equal") ? Code::equal : Code::ne, field(x, t), emit.constant(k));
    }
    Ref common(Node n) {
        Ref result = emit.constant(1);
        while (n.is("hp_and")) {
            pair(n, "hp_and");
            result = emit.binary(Code::bit_and, result, comparison(n[1]));
            n = n[0];
        }
        pair(n, "hp_equal");
        require(n[1] == body[3]);
        auto name = member(n[0], body[2]);
        require((outer == Type::i32 || outer == Type::integer) && get(types, name) == Column{outer, -1});
        require(key.empty() || key == name);
        key = name;
        return result;
    }
    // A selected vector can itself be narrowed by a mask in the
    // selected coordinate space. Two masks must share the same source
    // selection to be evaluated together.
    void scalar(const std::string& name, Node aggregation) {
        bool count = aggregation.is("hp_length");
        if (count)
            plain(aggregation, "hp_length");
        else {
            require(aggregation.is("hp_fold_add") && aggregation.label().empty() &&
                    number(aggregation[0], Type::i64) == 0);
        }
        auto source = pair(aggregation[1], "hp_select");
        Ref gate = 0;
        if (source[0].is("hp_select")) {
            gate = comparison(source[1], source[0][1]);
            source = pair(source[0], "hp_select");
        }
        auto mask = common(source[1]);
        if (gate)
            mask = emit.binary(Code::bit_and, mask, gate);
        auto kind = get(types, member(source[0], body[2])).type;
        auto amount = field(source[0], kind);
        if (count)
            amount = emit.constant(1);
        else {
            // At most INT32_MAX rows, each bounded by one signed
            // word. Every partial sum and every subset sum fits i64.
            require(kind == Type::i64);
            amount = emit.unary(Code::narrow32, amount);
        }
        auto target = layout.add(name, count ? Type::integer : Type::i64);
        effects.push_back({target, mask, amount, 0});
    }
    void grouped(const std::string& name, Node aggregation) {
        auto keys = pair(aggregation[0], "hp_join"), values = pair(aggregation[1], "hp_join");
        auto key_count = plain(packed(keys[0], Type::i32), "hp_iota").integer();
        require(key_count && *key_count >= 1 && *key_count <= 4096);
        auto seed = pair(values[0], "hp_repeat");
        require(flow::singleton(seed[0].op(), *key_count) && singleton(seed[1], Type::i64));
        auto bins = pair(keys[1], "hp_select");
        auto mask = common(bins[1]);
        auto column = field(bins[0], Type::i32);
        auto selected = values[1];
        Ref negative = 0;
        if (selected.is("hp_update_at")) {
            auto positions = selected[0];
            auto replace = selected[2];
            require(replace.is("hp_call") && !replace[1]);
            auto subset = pair(replace[2], "hp_select");
            require(subset[1] == positions && subset[0] == selected[1]);
            pure(replace[0], false);
            auto& mapper = graph.callee(replace[0]);
            auto flip = pair(expression(mapper), "hp_sub");
            require(number(flip[0], Type::i64) == 0 && flip[1] == mapper[3]);
            negative = comparison(plain(positions, "hp_where"), bins[1]);
            selected = selected[1];
        }
        pair(selected, "hp_select");
        require(selected[1] == bins[1]);
        auto amount = emit.unary(Code::narrow32, field(selected[0], Type::i64));
        if (negative)
            amount = emit.choose(negative, emit.sub(emit.constant(0), amount), amount);
        auto target = layout.add(name, Type::i64, unsigned(*key_count));
        effects.push_back({target, mask, amount, column});
    }
    Buffer accumulate(Node record) {
        auto columns = forms::fields(record);
        for (auto& [label, n] : columns) {
            if (n.is("hp_group_sum"))
                grouped(label, n);
            else
                scalar(label, n);
        }
        require(!key.empty() && layout.width <= 4096);
        auto data = emit.space(Type::i64, (layout.groups + 1) * layout.width);
        auto outer_key = get(row, key);
        auto valid = emit.binary(Code::bit_and, emit.cmp(Code::ge, outer_key, emit.constant(0)),
                                 emit.cmp(Code::lt, outer_key, emit.constant(layout.groups)));
        auto base = emit.mul(outer_key, emit.constant(layout.width));
        // A map of constant groups over the entire input becomes one
        // ordered scan. An out-of-domain key has no corresponding map cell.
        emit.when(valid);
        for (auto effect : effects) {
            auto index = emit.add(base, emit.constant(effect.target.start));
            auto delta = effect.amount;
            if (effect.bin) {
                // A new inner key would extend the grouped result and
                // can change the shape of the reduction. Preserve that
                // case by leaving it to the original group operation.
                emit.when(effect.condition);
                emit.check(emit.cmp(Code::ge, effect.bin, emit.constant(0)));
                emit.check(emit.cmp(Code::lt, effect.bin, emit.constant(effect.target.width)));
                index = emit.add(index, effect.bin);
            } else {
                delta = emit.choose(effect.condition, delta, emit.constant(0));
            }
            emit.write(data, index, emit.add(emit.read(data, index), delta));
            if (effect.bin)
                emit.end();
        }
        emit.end();
        return data;
    }
};
} // namespace

LoopPlan analyze(const ProgramGraph& graph, const Scope& root, Node answer) {
    require(answer.is("hp_call") && !answer[1]);
    auto input = root[3];
    auto program = &root;
    if (answer[2].is("hp_call")) {
        input = answer[2];
        auto transform = answer[0].resolve();
        require(transform.is("hp_rule_c"));
        program = &graph.callee(transform);
        answer = expression(*program);
        require(answer.is("hp_call") && !answer[1]);
    }
    auto map = answer[2];
    require(map.is("hp_each") && map[0] == (*program)[3]);
    auto each = map[2].resolve();
    require(each.is("hp_rule_cp") && each[2].resolve().is("hp_any"));
    auto& reducer = graph.callee(each);
    auto types = forms::schema(each[4]);
    require(program->constructor.is("hp_rule_c") && forms::schema(program->constructor[2]) == types);
    auto domain = map[1];
    auto key_type = Type::integer;
    if (domain.is("hp_field")) {
        key_type = Type::i32;
        domain = packed(domain, key_type);
    }
    auto size = plain(domain, "hp_iota").integer();
    require(size && *size >= 1 && *size <= 1024);
    Builder emit;
    Table table{emit, graph, {}, {}};
    table.layout.groups = unsigned(*size);
    fields::Projection projection(emit, graph);
    auto rows = projection.prepare(input, root, types);
    auto i = emit.range(rows);
    auto row = projection.read(i);
    Grouping group{emit, graph, reducer, types, row, table.layout, key_type, {}, {}};
    table.data = group.accumulate(expression(reducer));
    emit.next();
    joint(emit, projection, row, table.layout, group.effects, get(row, group.key), i, table.data);
    table.render(answer[0].resolve());
    return emit.finish();
}
} // namespace hap::transform::loops::groups

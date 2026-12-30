#include "transform/loops/composition.hpp"
#include "transform/loops/terms.hpp"
#include "transform/loops/pipeline.hpp"

namespace hap::transform::loops::composition {
const LoopPlan& Library::lookup(const ProgramGraph& graph, const Scope& body) {
    auto [p, fresh] = plans.try_emplace(&body);
    if (fresh) {
        try {
            auto result = observations(graph, body);
            if (result.valid())
                p->second = std::move(result);
        } catch (const Decline&) {
            auto result = Analysis(graph).prove(body);
            if (result.valid())
                p->second = std::move(result);
        }
    }
    require(p->second.has_value());
    return *p->second;
}
LoopPlan Library::match(const ProgramGraph& graph, const Scope& body) {
    try {
        return lookup(graph, body);
    } catch (const Decline&) {
        require(std::ranges::count_if(body.fn->code, [](auto& op) { return op.target == "hp_call"; }) >= 2);
        return Chain{*this, graph, body}.prove();
    }
}

Item item(Kind kind, Type type, Ref ref) {
    auto x = std::make_shared<Value>();
    x->kind = kind;
    x->type = type;
    x->ref = ref;
    return x;
}
Item vector(Buffer storage, Ref length, Bound capacity) {
    auto x = item(Kind::vector, storage.type, length);
    x->data = storage;
    x->capacity = capacity;
    return x;
}
Item Value::field(std::string_view name) const {
    require(!name.empty());
    if (kind == Kind::external) {
        require(source.field.empty());
        auto x = item(Kind::external);
        x->source = {source.base, std::string(name)};
        return x;
    }
    require(kind == Kind::record);
    return forms::get(fields, name);
}

void Chain::conforms(Node pattern, Item x, unsigned depth) {
    require(depth < 16);
    pattern = pattern.resolve();
    if (pattern.is("hp_record")) {
        auto fields = forms::fields(pattern);
        require(x->kind == Kind::record && fields.size() == x->fields.size());
        for (auto& [key, p] : fields)
            conforms(p, x->field(key), depth + 1);
        return;
    }
    auto col = forms::shape(pattern);
    auto value = bind(x, col.type, col.length != 0);
    if (col.length > 0)
        emit.same(value->ref, emit.constant(col.length));
}
Item Chain::apply(Node call, Item x) {
    require(!call[1] && ++calls <= 12 && call[0].is("hp_field") && call[0][0].id == 1);
    auto origin = call[0].resolve();
    // A closure constructed outside this equation already exists. Its
    // factory must directly return this single lexical rule on all paths.
    if (origin.is("hp_call")) {
        require(origin.scope != &body && !origin[1]);
        auto maker = unique_function(graph, origin[0]);
        require(maker.is("hp_rule_p"));
        origin = expression(graph.callee(maker));
        require(origin.is("hp_rule_p") || origin.is("hp_rule_c"));
    }
    auto rule = unique_function(graph, origin);
    require(rule.is("hp_rule_p") || rule.is("hp_rule_c"));
    if (x->kind == Kind::pieces)
        x = combine(x);
    signature(rule, false, true, [&](Node pattern, bool) { conforms(pattern, x); });
    return invoke(library.lookup(graph, graph.callee(rule)), x);
}

Item Chain::evaluate(Node n) {
    require(n && n.scope == &body);
    auto& result = values[n.id];
    if (result)
        return result;
    if (n.id == 2 || n.id == 3) {
        result = item(Kind::external);
        result->source = {n.id, {}};
    } else if (n.is("hp_field"))
        result = evaluate(n[0])->field(n.label());
    else if (n.is("hp_call"))
        result = apply(n, evaluate(n[2]));
    else if (auto k = n.integer())
        result = item(Kind::scalar, Type::integer, emit.constant(*k));
    else if (n.is("hp_text")) {
        auto& text = n.op().args[0].text;
        require(n.op().args[1].bits == 2 && text.find('\0') == text.npos && text.size() <= 4096);
        result = item(Kind::pieces, Type::u8, emit.constant(int64_t(text.size())));
        result->pieces.push_back({{}, result->ref, 0, text});
        result->capacity = Bound::fixed(text.size());
    } else if (n.is("hp_length")) {
        auto x = evaluate(plain(n, "hp_length"));
        require(x->kind == Kind::vector || x->kind == Kind::pieces);
        result = item(Kind::scalar, Type::integer, x->ref);
    } else if (n.is("hp_sub") || n.is("hp_residue")) {
        pair(n, n.op().target);
        auto a = evaluate(n[0]), b = evaluate(n[1]);
        require(a->kind == Kind::scalar && b->kind == Kind::scalar && a->type == Type::integer &&
                b->type == Type::integer);
        auto val = n.is("hp_sub") ? emit.sub(a->ref, b->ref) : emit.binary(Code::residue, b->ref, a->ref);
        result = item(Kind::scalar, Type::integer, val);
    } else if (n.is("hp_repeat")) {
        pair(n, "hp_repeat");
        auto count = evaluate(single(n[0]));
        require(count->kind == Kind::scalar && count->type == Type::integer && n[1].is("hp_array_literal"));
        auto& raw = n[1].op().args[0].text;
        require(!raw.empty() && forms::singleton(n[1], Type::u8, uint8_t(raw.back())));
        auto length = emit[count->ref];
        require(length.op == Code::literal || (length.op == Code::residue && emit.literal(length.b)));
        auto limit = length.op == Code::literal ? length.value : emit[length.b].value;
        require(limit >= 0 && limit <= 65536);
        result = item(Kind::pieces, Type::u8, count->ref);
        result->capacity = Bound::fixed(uint64_t(limit));
        result->pieces.push_back({{}, count->ref, emit.constant(uint8_t(raw.back()))});
    } else if (n.is("hp_join")) {
        pair(n, "hp_join");
        auto a = evaluate(n[0]), b = evaluate(n[1]);
        result = item(Kind::pieces, Type::u8, emit.add(a->ref, b->ref));
        result->append(*a);
        result->append(*b);
    } else
        throw Decline{};
    return result;
}
LoopPlan Chain::prove() {
    auto result = evaluate(expression(body));
    if (result->kind == Kind::pieces)
        result = combine(result);
    require(calls >= 2);
    if (result->kind == Kind::vector)
        emit.vector_result(result->data, result->ref);
    else {
        require(result->kind == Kind::scalar);
        emit.result(result->type, result->ref);
    }
    auto plan = emit.finish();
    plan.description = "composed " + std::to_string(calls) + " pure calls with private columns";
    pipeline::connect(plan);
    return plan;
}
} // namespace hap::transform::loops::composition

#include "transform/edits/domain.hpp"
#include "ir/specialization.hpp"
namespace hap::transform::edits {
V Analysis::argument(Input input) {
    auto item = make(Kind::argument);
    item->input = std::move(input);
    return item;
}
V Analysis::lexical(Node n, V captures) {
    auto x = n.resolve();
    require(bool(x));
    const auto callable = x.is("hp_function") || x.op().target.starts_with("hp_rule_");
    auto value = make(callable ? Kind::verb : Kind::symbol, 0, 0, captures);
    value->source = x;
    return value;
}

void Analysis::check(Node pattern, V x, unsigned depth) const {
    require(depth < 16);
    pattern = pattern.resolve();
    if (pattern.is("hp_record")) {
        require(is(x, Kind::record));
        size_t count = 0;
        for (auto f = pattern[0]; f; f = f[0]) {
            require(f.is("hp_with"));
            check(f[1], x->get(f.label()), depth + 1);
            ++count;
        }
        require(count == x->fields.size());
        return;
    }
    if (pattern.is("hp_type") && pattern[1].is("hp_flag")) {
        require(is(x, Kind::flag) || is(x, Kind::condition));
        return;
    }
    if (pattern.is("hp_dimension")) {
        require(pattern.label() == ":" && pattern[0].is("hp_form"));
        const auto& type = pattern[0].op().args[0].text;
        if (type == "u8" && is(x, Kind::trace))
            require(!pattern[1]); // variable length on every iteration
        else {
            require((type == "ℤ" && is(x, Kind::buffer)) || (type == "u8" && is(x, Kind::image)));
            if (pattern[1])
                require(pattern[1].integer() == int64_t(plan.cells) * (type == "u8" ? 2 : 1));
        }
        return;
    }
    require(pattern.is("hp_form"));
    if (pattern.op().args[0].text == "flag") {
        require(is(x, Kind::flag) || is(x, Kind::condition));
        return;
    }
    require(pattern.op().args[0].text == "ℤ" &&
            (is(x, Kind::number) || is(x, Kind::load) || is(x, Kind::lookup) || is(x, Kind::row) ||
             is(x, Kind::length) || is(x, Kind::remainder) || is(x, Kind::delta)));
}

V Analysis::call(V function, V left, V right) {
    require(is(function, Kind::verb) && nesting < 16);
    const auto& f = graph.callee(function->source);
    signature(function->source, left, right, [&](Node pattern, V value) { check(pattern, value); });
    peak = std::max(peak, ++nesting);
    auto result = body(f, function->parent, left, right);
    --nesting;
    return result;
}

V Analysis::field(Node node, V x) {
    auto name = node.label();
    if (is(x, Kind::argument)) {
        require(x->input.field.empty());
        const Input input{x->input.base, std::string(name)};
        accessed.push_back(input);
        return argument(input);
    }
    if (name == "packed" && is(x, Kind::packed))
        return make(Kind::image, 0, 0, x->parent);
    require(is(x, Kind::record));
    return x->get(name);
}

V Analysis::body(const Scope& scope, V env, V left, V right) {
    const auto& fn = *scope.fn;
    require(fn.values < 512 && fn.code.size() < 512);
    std::vector<V> inputs(fn.values + 1);
    inputs[1] = env;
    inputs[2] = left;
    inputs[3] = right;
    for (size_t i = 0; i < fn.code.size(); ++i) {
        require(++budget < 80000);
        const auto& op = fn.code[i];
        Node n = scope[op.result];
        auto a = inputs[flow::value(op, 0)], b = inputs[flow::value(op, 1)], c = inputs[flow::value(op, 2)];
        switch (op.action) {
        case Action::finish:
            require(a != nullptr);
            return a;
        case Action::jump_unless:
            if (!decide(a)) {
                do {
                    require(++i < fn.code.size());
                } while (fn.code[i].action != Action::label || fn.code[i].target != op.target);
            }
            break;
        case Action::call:
            if (n.is("hp_field") && n[0].id == 1 && !env)
                inputs[op.result] = lexical(n);
            else
                inputs[op.result] = instruction(n, a, b, c);
            break;
        default:
            throw Decline{};
        }
    }
    throw Decline{};
}

V Analysis::instruction(Node n, V a, V b, V c) {
    const auto& op = n.op().target;
    require(!is(a, Kind::previous) && !is(b, Kind::previous) && !is(c, Kind::previous));
    if (op == "hp_field")
        return field(n, a);
    if (op == "hp_with" || op == "hp_union") {
        require((!a || is(a, Kind::record)) && b);
        auto rec = make(Kind::record);
        if (a)
            rec->fields = a->fields;
        if (op == "hp_with")
            require(rec->fields.emplace(n.label(), b).second);
        else {
            require(a && is(b, Kind::record));
            for (auto& [key, item] : b->fields)
                rec->fields.insert_or_assign(key, item);
        }
        require(rec->fields.size() <= 32);
        return rec;
    }
    if (op == "hp_record") {
        require(is(a, Kind::record));
        return a;
    }
    if (op == "hp_call")
        return call(a, b, c);
    if (op == "hp_function" || op.starts_with("hp_rule_"))
        return lexical(n, b);
    if (op == "hp_form" || op == "hp_any")
        return lexical(n);
    if (op == "hp_guard") {
        require(is(a, Kind::flag) || is(a, Kind::condition));
        return a;
    }
    if (op == "hp_fold") {
        require(is(c, Kind::record) && c->fields.size() == 1);
        return fold(a, b, c->get("verb"));
    }
    if (op == "hp_number" || op == "hp_array_literal" || op == "hp_text" || op == "hp_flag")
        return literal(n);
    if (op == "hp_iota") {
        require(!a);
        if (is(b, Kind::number) && fits(b->n))
            return make(Kind::offsets, b->n, 1);
        require(is(b, Kind::argument) && !stepping && !plan.count.valid());
        plan.count = b->input;
        return make(Kind::position, 0, 1);
    }
    if (op == "hp_take") {
        require(is(a, Kind::number) && fits(a->n) && a->n && is(b, Kind::raw) && !seed && !stepping);
        plan.cells = unsigned(a->n);
        return seed = make(Kind::buffer);
    }
    if (op == "hp_select") {
        require(n.label().empty());
        return select(a, b);
    }
    if (op == "hp_update_at")
        return update(a, b, c);
    if (op == "hp_join")
        return join(a, b);
    if (op == "hp_length") {
        require(stepping && b == trace && !a);
        return make(Kind::length);
    }
    if (op == "hp_widen" && is(b, Kind::argument)) {
        require(!a && !plan.source.valid());
        plan.source = b->input;
        return make(Kind::raw);
    }
    if (op == "hp_add" || op == "hp_sub" || op == "hp_mul" || op == "hp_residue")
        return arithmetic(op, a, b);
    if (op == "hp_equal" || op == "hp_ne" || op == "hp_and" || op == "hp_or" || op == "hp_not" ||
        op == "hp_lt")
        return predicate(op, a, b);
    return layout(n, a, b);
}

std::optional<OrderedEdits> Analysis::prove(const Scope& scope) {
    try {
        const auto& f = *scope.fn;
        if (f.visible || f.code.size() > 128 ||
            !std::ranges::any_of(f.code, [](auto& op) { return op.target == "hp_fold"; }))
            return {};
        auto result = body(scope, nullptr, argument({2, {}}), argument({3, {}}));
        require(finished && peak <= 16);
        if (result == trace)
            plan.output = Output::trace;
        else if (is(result, Kind::image) && result->parent == seed)
            plan.output = Output::words;
        else {
            require(is(result, Kind::result));
            plan.output = Output(result->n);
        }
        for (const auto& input : accessed)
            require(input == plan.count || input == plan.source);
        require(plan.count != plan.source);
        plan.checked_indices.assign(indices.begin(), indices.end());
        if (plan.valid())
            return std::move(plan);
    } catch (const Decline&) {
    }
    return {};
}
} // namespace hap::transform::edits

namespace hap::transform {
void ordered_edits(ir::Program& program) {
    using namespace equations;
    ProgramGraph graph(program);
    std::vector<std::pair<Function*, OrderedEdits>> pending;
    for (auto& f : program.functions)
        if (auto plan = edits::Analysis(graph).prove(graph[f.symbol]))
            pending.emplace_back(&f, std::move(*plan));
    for (auto& [fn, plan] : pending) {
        auto name = fn->symbol + "$edits";
        program.notes.push_back(fn->title + "  reversible indexed fold, " + std::to_string(plan.cells) +
                                " cells, " + std::to_string(plan.branches.size()) + " decisions " + name);
        const auto left = plan.dyad() ? Arg::value(2) : Arg{};
        specialize(program, *fn, 0, {name, std::move(plan)}, left, Arg::value(3), fn->code.front().args[3]);
    }
}
} // namespace hap::transform

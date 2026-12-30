#pragma once
#include "transform/expression.hpp"
#include "ir/specialization.hpp"

namespace hap::transform::equations {
// All proofs see the same definitions, even when a caller and one of
// the functions it uses are both eligible for lowering. Only mutate
// the program once no proof holds an instruction pointer.
template <class Plan, class Match, class Message>
void analyze(Program& program, std::string_view suffix, Match match, Message message) {
    ProgramGraph g(program);
    std::vector<std::pair<Function*, Plan>> found;
    for (auto& f : program.functions) {
        if (f.visible || f.code.empty() || f.code.front().args[3].kind != Arg::Kind::string)
            continue;
        try {
            auto plan = match(g, g[f.symbol]);
            if (plan.valid())
                found.emplace_back(&f, std::move(plan));
        } catch (const Decline&) {
        }
    }
    for (auto& [f, plan] : found) {
        auto name = f->symbol + "$" + std::string(suffix);
        program.notes.push_back(f->title + "  " + message(plan) + " " + name);
        const auto left = plan.dyad() ? Arg::value(2) : Arg{};
        specialize(program, *f, 0, {name, std::move(plan)}, left, Arg::value(3), f->code.front().args[3]);
    }
}
inline Input formal(Node n, const Scope& root) {
    n = n.resolve();
    std::string field;
    if (n.is("hp_field")) {
        field = n.label();
        require(!field.empty());
        n = n[0].resolve();
    }
    require(n.scope == &root && (n.id == 2 || n.id == 3));
    return {n.id, std::move(field)};
}
inline Node plain(Node n, std::string_view expected) {
    require(n.is(expected) && !n[0] && n.label().empty());
    return n[1];
}
inline Node pair(Node n, std::string_view expected) {
    require(n.is(expected) && n[0] && n[1] && n.label().empty());
    return n;
}
inline Node single(Node n) {
    require(n.is("hp_stack") && n[0].is("hp_push") && !n[0][0]);
    return n[0][1];
}
inline Node step_rule(Node fold) {
    require(fold.is("hp_fold") && fold[2].is("hp_with") && !fold[2][0] && fold[2].label() == "verb");
    return fold[2][1];
}
inline void pure(Node rule, bool dyad) {
    signature(rule, dyad, true, [](Node, bool) { throw Decline{}; });
}

// A single early return. The guard and both arms must account for
// all executable operations, including projections and captures.
struct Split {
    Node test, yes, no;
};
inline Split choice(const Scope& scope) {
    auto& fn = *scope.fn;
    const auto& code = fn.code;
    require(code.size() >= 5 && code.size() <= 256 && code.back().action == Action::finish);
    Split result;
    result.no = scope[flow::value(code.back(), 0)];
    require(bool(result.no));
    std::vector<bool> live(fn.values + 1);
    live[result.no.id] = true;
    std::string_view target;
    for (size_t i = code.size() - 1; i-- > 0;) {
        auto& op = code[i];
        if (op.action == Action::label) {
            require(!result.yes && i > 1 && code[i - 1].action == Action::finish);
            target = op.target;
            result.yes = scope[flow::value(code[--i], 0)];
            require(bool(result.yes));
            live[result.yes.id] = true;
        } else if (op.action == Action::jump_unless) {
            require(!result.test && result.yes && op.target == target);
            auto guard = scope[flow::value(op, 0)];
            require(guard.is("hp_guard"));
            result.test = guard[0];
            live[guard.id] = true;
        } else {
            require(op.action == Action::call && op.result && live[op.result]);
            for (auto& a : op.args)
                if (a.kind == Arg::Kind::value)
                    live[a.id()] = true;
        }
    }
    require(bool(result.test));
    return result;
}
} // namespace hap::transform::equations

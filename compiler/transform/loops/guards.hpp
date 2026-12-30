#pragma once
#include "transform/analysis.hpp"

namespace hap::transform::loops {
using namespace equations;
struct Arm {
    Node test, answer;
};
struct Branches {
    std::vector<Arm> arms;
    Node last;
};
// A sequence of early returns with a final fallthrough. Prove that
// guard edges and labels agree, and that no dead call could be lost
// when translating the arms to another control-flow structure.
inline Branches branches(const Scope& scope) {
    auto& fn = *scope.fn;
    const auto& code = fn.code;
    require(code.size() >= 5 && code.size() <= 512 && code.back().action == Action::finish);
    Branches out;
    out.last = scope[flow::value(code.back(), 0)];
    require(bool(out.last));
    std::vector<bool> live(fn.values + 1);
    live[out.last.id] = true;
    Node answer;
    std::string_view target;
    for (size_t i = code.size() - 1; i-- > 0;) {
        auto& op = code[i];
        if (op.action == Action::label) {
            require(!answer && i > 1 && code[i - 1].action == Action::finish);
            target = op.target;
            answer = scope[flow::value(code[--i], 0)];
            require(bool(answer));
            live[answer.id] = true;
        } else if (op.action == Action::jump_unless) {
            require(answer && target == op.target);
            auto condition = scope[flow::value(op, 0)];
            require(condition.is("hp_guard") && condition[0]);
            live[condition.id] = true;
            out.arms.push_back({condition[0], answer});
            answer = {};
        } else {
            require(op.action == Action::call && op.result && live[op.result]);
            for (auto& x : op.args)
                if (x.kind == Arg::Kind::value)
                    live[x.id()] = true;
        }
    }
    require(!answer && !out.arms.empty());
    std::ranges::reverse(out.arms);
    return out;
}
inline Node replacement(const ProgramGraph& graph, Node n) {
    require(n.is("hp_update_at"));
    auto call = n[2];
    require(call.is("hp_call") && !call[1]);
    auto selected = pair(call[2], "hp_select");
    require(selected[0] == n[1] && selected[1] == n[0]);
    pure(call[0], false);
    auto value = expression(graph.callee(call[0]));
    require(value.is("hp_field") && value[0].id == 1);
    return value.resolve();
}
} // namespace hap::transform::loops

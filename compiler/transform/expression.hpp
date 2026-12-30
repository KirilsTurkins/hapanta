#pragma once
#include "transform/equations.hpp"

namespace hap::transform::equations {
// Substituting a straight-line expression is safe only when every
// instruction is represented. An unused call can still fault or perform
// a request. Per-operator proofs must account for each argument too.
inline Node expression(const Scope& scope) {
    const auto& fn = *scope.fn;
    require(!fn.code.empty() && fn.code.size() <= 512 && fn.code.back().action == Action::finish);
    auto result = scope[flow::value(fn.code.back(), 0)];
    require(bool(result));
    std::vector<bool> live(fn.values + 1);
    live[result.id] = true;
    for (size_t i = fn.code.size() - 1; i-- > 0;) {
        const auto& op = fn.code[i];
        require(op.action == Action::call && op.result && live[op.result]);
        for (const auto& arg : op.args)
            if (arg.kind == Arg::Kind::value)
                live[arg.id()] = true;
    }
    return result;
}
inline Input input(Node n) {
    std::string name;
    if (n.is("hp_field")) {
        name = n.label();
        require(!name.empty());
        n = n[0];
    }
    require(n.id == 2 || n.id == 3);
    return {n.id, std::move(name)};
}
inline unsigned dimensions(Node n, std::string_view type) {
    unsigned rank = 0;
    for (; n.is("hp_dimension"); n = n[0]) {
        require(!n[1] && n.label() == ":");
        ++rank;
    }
    require(n.is("hp_form") && n.op().args[0].text == type);
    return rank;
}
inline Node checked(Node n, std::string_view type, unsigned rank) {
    require(n.is("hp_check") && dimensions(n[1], type) == rank);
    return n[0];
}
inline bool fixed(Node n, std::string_view type, int64_t value) {
    return n.is("hp_number") && n.label() == type && n.op().args[0].bits == uint64_t(value);
}
} // namespace hap::transform::equations

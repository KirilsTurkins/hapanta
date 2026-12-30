#pragma once
#include "transform/flow.hpp"
#include <limits>

// Inspect immutable lexical bindings while the original equations,
// record labels and call patterns are still present in the IR.
namespace hap::transform::equations {
using namespace ir;
struct Decline {};
inline void require(bool test) {
    if (!test)
        throw Decline{};
}
struct Scope;
struct Node {
    const Scope* scope = nullptr;
    Id id = 0;
    explicit operator bool() const {
        return id != 0;
    }
    bool operator==(const Node&) const = default;
    const Instruction& op() const;
    bool is(std::string_view target) const {
        return id && op().target == target;
    }
    Node operator[](size_t i) const;
    Node resolve() const;
    Node find(std::string_view field) const;
    std::string_view label() const {
        return op().args[2].text;
    }
    std::optional<int64_t> integer() const {
        return flow::integer(op());
    }
};
struct Scope {
    const Function* fn;
    std::vector<const Instruction*> definitions;
    Node constructor;
    Node operator[](Id id) const {
        return id ? Node{this, id} : Node{};
    }
};
inline const Instruction& Node::op() const {
    static const Instruction empty{};
    const auto* p = scope ? scope->definitions.at(id) : nullptr;
    return p ? *p : empty;
}
inline Node Node::operator[](size_t i) const {
    return scope ? (*scope)[flow::value(op(), i)] : Node{};
}
inline Node Node::find(std::string_view name) const {
    for (auto fields = *this; fields; fields = fields[0]) {
        require(fields.is("hp_with"));
        if (fields.label() == name)
            return fields[1];
    }
    throw Decline{};
}
inline Node Node::resolve() const {
    auto x = *this;
    for (unsigned depth = 0; x.is("hp_field") && x[0].id == 1; ++depth) {
        require(depth < 32 && x.scope->constructor.id);
        x = x.scope->constructor[1].find(x.label());
    }
    return x;
}

class ProgramGraph {
    std::map<std::string, Scope, std::less<>> bodies;

  public:
    explicit ProgramGraph(const Program& p) {
        for (const auto& f : p.functions) {
            auto& scope = bodies[f.symbol];
            scope.fn = &f;
            scope.definitions.resize(f.values + 1);
            for (const auto& op : f.code)
                if (op.result)
                    scope.definitions[op.result] = &op;
        }
        for (const auto& [_, scope] : bodies)
            for (const auto& op : scope.fn->code)
                if ((op.target == "hp_function" || op.target.starts_with("hp_rule_")) &&
                    op.args[0].kind == Arg::Kind::address) {
                    auto it = bodies.find(op.args[0].text);
                    if (it == bodies.end())
                        continue;
                    auto& origin = it->second.constructor;
                    // More than one construction site is not a unique binding.
                    origin = origin.scope ? Node{origin.scope, 0} : scope[op.result];
                }
    }
    const Scope& operator[](const std::string& symbol) const {
        auto it = bodies.find(symbol);
        require(it != bodies.end());
        return it->second;
    }
    const Scope& callee(Node n) const {
        require(n.is("hp_function") || n.op().target.starts_with("hp_rule_"));
        auto& body = (*this)[n.op().args[0].text];
        require(body.constructor == n);
        return body;
    }
};

// The only signatures accepted here are direct pure rules and plain
// lambdas. The caller must discharge the typed argument obligations.
template <class T, class Check> void signature(Node rule, T left, T right, Check check) {
    const auto& op = rule.op();
    require(bool(right));
    if (rule.is("hp_function")) {
        require(!left && !rule[2]);
        return;
    }
    require(op.target.starts_with("hp_rule_"));
    const auto kinds = std::string_view(op.target).substr(8);
    require(kinds.size() == (left ? 2 : 1));
    auto check_parameter = [&](Node parameter, char kind, T x) {
        const auto pattern = parameter.resolve();
        if (kind == 'p')
            require(pattern.is("hp_any"));
        else {
            require(kind == 'c');
            check(pattern, x);
        }
    };
    if (left)
        check_parameter(rule[4], kinds.front(), left);
    check_parameter(rule[2], kinds.back(), right);
}
} // namespace hap::transform::equations

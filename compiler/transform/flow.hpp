#pragma once
#include "ir/program.hpp"
#include "ir/input.hpp"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <optional>

namespace hap::transform::flow {
using namespace ir;
using Bodies = std::map<std::string, const Function*>;

inline Id value(const Instruction& op, size_t i) {
    return op.args[i].kind == Arg::Kind::value ? op.args[i].id() : 0;
}
inline std::optional<int64_t> integer(const Instruction& op) {
    if (op.target != "hp_number" || op.args[2].text != "ℤ")
        return {};
    int64_t n;
    const auto& s = op.args[1].text;
    const auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), n);
    if (error != std::errc{} || end != s.data() + s.size())
        return {};
    return n;
}
inline bool singleton(const Instruction& op, int64_t n) {
    const auto& data = op.args[0].text;
    if (op.target != "hp_array_literal" || op.args[2].text != "ℤ" || data.size() != 17 || data[0] != 1)
        return false;
    size_t count;
    int64_t item;
    std::memcpy(&count, data.data() + 1, 8);
    std::memcpy(&item, data.data() + 9, 8);
    return count == 1 && item == n;
}

// Symbolic edges, never addresses in the emitted program. An environment
// read follows its exact lexical binding. Equal SSA indices in different
// equations are deliberately different values.
class Body;
struct Edge {
    const Body* scope = nullptr;
    Id id = 0;
    explicit operator bool() const {
        return bool(id);
    }
    bool operator==(const Edge&) const = default;
    const Instruction& op() const;
    bool is(std::string_view target) const {
        return id && op().target == target;
    }
    Edge operator[](size_t i) const;
    bool number(int64_t n) const {
        return id && integer(op()) == n;
    }
    Edge other(Edge one) const {
        return (*this)[0] == one ? (*this)[1] : (*this)[1] == one ? (*this)[0] : Edge{};
    }
    Edge field(std::string_view name) const {
        for (auto v = *this; v.is("hp_with"); v = v[0])
            if (v.op().args[2].text == name)
                return v[1];
        return {};
    }
    Edge single() const {
        auto list = (*this)[0];
        return is("hp_stack") && list.is("hp_push") && !list[0] ? list[1] : Edge{};
    }
    Input input(const Body& root) const {
        const auto from = is("hp_field") ? (*this)[0] : *this;
        if (from.scope != &root || (from.id != 2 && from.id != 3))
            return {};
        return {from.id, is("hp_field") ? op().args[2].text : std::string{}};
    }
};

class Body {
    std::vector<const Instruction*> definitions;
    std::map<std::string, Edge> environment;

  public:
    const Function& fn;
    bool complete = false;
    // Whole straight-line substitutions must account for discarded work
    // too. Every instruction must feed the answer, even a pure check.
    explicit Body(const Function& f, Edge env = {}) : definitions(f.values + 1), fn(f) {
        if (f.code.empty() || f.code.back().action != Action::finish)
            return;
        while (env) {
            if (!env.is("hp_with") || !environment.emplace(env.op().args[2].text, env[1]).second)
                return;
            env = env[0];
        }
        std::vector<bool> live(f.values + 1);
        live[value(f.code.back(), 0)] = true;
        size_t captures = 0;
        for (size_t i = f.code.size() - 1; i-- > 0;) {
            const auto& op = f.code[i];
            if (op.action != Action::call || !live[op.result])
                return;
            if (op.target == "hp_field" && value(op, 0) == 1) {
                if (!environment.contains(op.args[2].text))
                    return;
                ++captures;
            }
            definitions[op.result] = &op;
            for (const auto& a : op.args)
                if (a.kind == Arg::Kind::value)
                    live[a.id()] = true;
        }
        complete = captures == environment.size();
    }
    Edge operator[](Id id) const {
        if (!id)
            return {};
        const auto* op = definitions.at(id);
        if (op && op->target == "hp_field" && value(*op, 0) == 1)
            return environment.at(op->args[2].text);
        return {this, id};
    }
    Edge result() const {
        return complete ? (*this)[value(fn.code.back(), 0)] : Edge{};
    }
    friend struct Edge;
};

inline const Instruction& Edge::op() const {
    static const Instruction empty{};
    const auto* def = scope ? scope->definitions.at(id) : nullptr;
    return def ? *def : empty;
}
inline Edge Edge::operator[](size_t i) const {
    return scope ? (*scope)[value(op(), i)] : Edge{};
}

inline bool offset(Edge sum, int64_t n, Edge& rest) {
    if (!sum.is("hp_add"))
        return false;
    if (sum[0].number(n))
        rest = sum[1];
    else if (sum[1].number(n))
        rest = sum[0];
    else
        return false;
    return true;
}
} // namespace hap::transform::flow

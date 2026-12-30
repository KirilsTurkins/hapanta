#pragma once

#include "transform/bytes.hpp"

#include <algorithm>
#include <map>

namespace hap::transform::domain {
inline constexpr int missing = -1;
inline constexpr int flag = 256;
int evaluate(const ir::Instruction&, int a, int b);

// Both byte equations and variable-length output use the same control
// flow and checked scalar semantics. A proof must succeed on all paths
// reached by the 256 possible input bytes.
template <class T>
std::optional<ir::ByteMap> prove(const ir::Function& body, T& proof, const ByteCaptures& captures = {}) {
    using namespace ir;
    if (body.code.size() > 256 || body.values > 512)
        return {};
    std::map<std::string, size_t> labels;
    for (size_t i = 0; i < body.code.size(); ++i)
        if (body.code[i].action == Action::label)
            labels.emplace(body.code[i].target, i);
    std::vector<int> values(body.values + 1);
    // The preamble can borrow a closed helper from its lexical scope.
    // Resolve only direct captures with their own complete byte proof.
    // A reference to a helper is never a scalar value in this proof.
    std::vector<const ByteMap*> helpers;
    if (!captures.empty()) {
        helpers.resize(values.size());
        for (const auto& op : body.code) {
            if (op.target != "hp_field" || op.args[0].kind != Arg::Kind::value || op.args[0].id() != 1)
                continue;
            if (auto it = captures.find(op.args[2].text); it != captures.end())
                helpers.at(op.result) = it->second;
        }
    }
    ByteMap k;
    k.input_bytes = 1;
    for (int input = 0; input < 256; ++input) {
        std::fill(values.begin(), values.end(), missing);
        values[3] = input;
        proof.reset();
        bool done = false;
        for (size_t i = 0; i < body.code.size(); ++i) {
            const auto& op = body.code[i];
            auto read = [&](const Arg& x) {
                return x.kind == Arg::Kind::value ? values.at(x.id()) : missing;
            };
            const auto a = read(op.args[0]);
            if (op.action == Action::call) {
                if (!helpers.empty()) {
                    if (helpers.at(op.result))
                        continue;
                    if (op.target == "hp_call" && op.args[0].kind == Arg::Kind::value &&
                        op.args[1].kind == Arg::Kind::null) {
                        const auto* table = helpers.at(op.args[0].id());
                        const auto index = read(op.args[2]);
                        if (!table || index < 0 || index >= flag)
                            return {};
                        const auto byte = static_cast<unsigned char>(table->table.at(index));
                        values.at(op.result) = byte + (table->mode == ByteMode::predicate ? flag : 0);
                        continue;
                    }
                }
                const auto b = read(op.args[1]);
                auto value = evaluate(op, a, b);
                if (value == missing && !proof.other(op, b))
                    return {};
                values.at(op.result) = value;
            } else if (op.action == Action::finish) {
                if (!proof.append(k, op.args[0].id(), a))
                    return {};
                done = true;
                break;
            } else if (op.action == Action::jump_unless || op.action == Action::jump_if) {
                if (a < flag)
                    return {};
                if ((a == flag + 1) == (op.action == Action::jump_if)) {
                    const auto label = labels.find(op.target);
                    if (label == labels.end() || label->second <= i)
                        return {};
                    i = label->second;
                }
            } else if (op.action != Action::label)
                return {};
        }
        if (!done)
            return {};
    }
    return k;
}
} // namespace hap::transform::domain

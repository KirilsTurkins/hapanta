#pragma once

#include "ir/program.hpp"

#include <algorithm>
#include <map>

namespace hap::transform {
// Environments are private chains created by Builder::publish. Wait for
// pruning and counted-loop extraction, so every remaining user, including
// a copied iteration body, agrees on the same dense ordinal for a name.
inline void pack_captures(ir::Program& program) {
    using namespace ir;
    using K = Arg::Kind;
    using Chain = std::vector<Instruction*>;
    struct Plan {
        bool valid = true;
        std::vector<Chain> builds;
    };
    std::map<std::string, Plan> plans;
    std::map<std::string, Function*> bodies;
    for (auto& f : program.functions) {
        bodies.emplace(f.symbol, &f);
        std::vector<unsigned> users(f.values + 1);
        std::vector<Instruction*> defs(f.values + 1);
        for (auto& op : f.code) {
            if (op.result)
                defs[op.result] = &op;
            for (auto& arg : op.args)
                if (arg.kind == K::value)
                    ++users[arg.id()];
        }
        for (auto& op : f.code) {
            if (op.target != "hp_function" && !op.target.starts_with("hp_rule_") && op.target != "hp_test")
                continue;
            if (op.args[1].kind != K::value)
                continue;
            auto& plan = plans[op.args[0].text];
            auto& chain = plan.builds.emplace_back();
            auto at = op.args[1];
            while (at.kind == K::value && users[at.id()] == 1) {
                auto p = defs[at.id()];
                if (!p || p->target != "hp_with")
                    break;
                chain.push_back(p);
                at = p->args[0];
            }
            if (at.kind != K::null || chain.empty() || chain.size() > UINT32_MAX)
                plan.valid = false;
            std::reverse(chain.begin(), chain.end());
            if (!std::equal(chain.begin(), chain.end(), plan.builds[0].begin(), plan.builds[0].end(),
                            [](auto a, auto b) { return a->args[2].text == b->args[2].text; }))
                plan.valid = false;
        }
    }
    size_t converted = 0;
    for (auto& [symbol, plan] : plans) {
        if (!plan.valid || !bodies.contains(symbol))
            continue;
        const auto& chain = plan.builds.front();
        std::map<std::string, uint64_t> slots;
        for (size_t i = 0; i < chain.size(); ++i)
            slots.emplace(chain[i]->args[2].text, (uint64_t(chain.size()) << 32) | (i + 1));
        if (slots.size() != chain.size())
            continue;
        Chain captures;
        auto inspect = [&](Function& f) {
            if (f.visible)
                return false;
            for (auto& op : f.code)
                for (auto& arg : op.args) {
                    if (arg.kind != K::value || arg.id() != 1)
                        continue;
                    if (&arg != &op.args[0])
                        return false;
                    if (op.target == "hp_cycle" || op.target == "hp_indexed_cycle" ||
                        op.target == "hp_edit_cycle")
                        continue;
                    // Named indexed edits still inspect the environment by name.
                    if (op.target != "hp_field" || !slots.contains(op.args[2].text))
                        return false;
                    captures.push_back(&op);
                }
            return true;
        };
        if (!inspect(*bodies.at(symbol)))
            continue;
        if (auto it = bodies.find(symbol + "$cycle"); it != bodies.end() && !inspect(*it->second))
            continue;
        if (captures.empty())
            continue;
        for (auto& build : plan.builds)
            for (auto p : build) {
                p->target = "hp_slot";
                p->args[4] = Arg::imm(slots.at(p->args[2].text));
            }
        for (auto p : captures)
            p->args[1] = Arg::imm(slots.at(p->args[2].text));
        ++converted;
    }
    if (converted)
        program.notes.push_back("Indexed " + std::to_string(converted) + " closure environments");
}
} // namespace hap::transform

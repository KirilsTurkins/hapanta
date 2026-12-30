#pragma once

#include "ir/program.hpp"

#include <map>
#include <set>
#include <stdexcept>

namespace hap::ir {
// A capture builder is linear. No partially constructed environment can
// escape, and every entry into a body must supply the same ordered names.
inline void verify_captures(const Program& p) {
    using K = Arg::Kind;
    using Names = std::vector<std::string>;
    struct Slots {
        size_t count = 0;
        Names names;
    };
    std::map<std::string, Names> layouts;
    auto fail = [](const std::string& symbol) {
        throw std::logic_error(symbol + ": inconsistent closure layout");
    };
    for (auto& f : p.functions) {
        std::map<Id, Slots> pending;
        std::set<Id> used;
        for (auto& op : f.code) {
            const bool publish =
                op.target == "hp_function" || op.target.starts_with("hp_rule_") || op.target == "hp_test";
            Slots slots;
            for (size_t i = 0; i < op.args.size(); ++i) {
                const auto& arg = op.args[i];
                if (arg.kind != K::value)
                    continue;
                if (used.contains(arg.id()))
                    fail(f.symbol);
                if (auto it = pending.find(arg.id()); it != pending.end()) {
                    if (!(i == 0 && (op.target == "hp_slot" || op.target == "hp_retire")) &&
                        !(i == 1 && publish))
                        fail(f.symbol);
                    used.insert(arg.id());
                    slots = std::move(it->second);
                    pending.erase(it);
                }
            }
            if (op.target == "hp_slot") {
                const auto packed = op.args[4].bits;
                const auto index = uint32_t(packed);
                const auto n = packed >> 32;
                if (op.action != Action::call || !n || n > f.code.size() || index != slots.names.size() + 1 ||
                    index > n || (index == 1 ? op.args[0].kind != K::null : slots.count != n) ||
                    op.args[1].kind != K::value || op.args[2].kind != K::string || op.args[2].text.empty() ||
                    op.args[3].kind != K::string || op.args[4].kind != K::immediate)
                    fail(f.symbol);
                slots.count = n;
                slots.names.push_back(op.args[2].text);
                pending.emplace(op.result, std::move(slots));
            } else if (publish) {
                if (slots.names.size() != slots.count)
                    fail(f.symbol);
                const auto& name = op.args[0].text;
                auto [it, first] = layouts.try_emplace(name, slots.names);
                if (!first && it->second != slots.names)
                    fail(name);
            } else if (slots.count)
                pending.emplace(op.result, std::move(slots));
        }
        if (!pending.empty())
            fail(f.symbol);
    }
    for (auto& f : p.functions) {
        auto body = f.symbol;
        if (body.ends_with("$cycle"))
            body.resize(body.size() - 6);
        auto it = layouts.find(body);
        const auto n = it == layouts.end() ? 0 : it->second.size();
        if (n && f.visible)
            fail(f.symbol);
        for (auto& op : f.code) {
            if (op.target == "hp_capture") {
                const auto packed = op.args[1].bits;
                const auto index = uint32_t(packed);
                if (n == 0) {
                    if (op.args[1].kind != K::null)
                        fail(f.symbol);
                } else if (op.args[1].kind != K::immediate || (packed >> 32) != n || !index || index > n ||
                           it->second[index - 1] != op.args[2].text)
                    fail(f.symbol);
            } else if (n && op.target != "hp_cycle" && op.target != "hp_indexed_cycle" &&
                       op.target != "hp_edit_cycle") {
                for (auto& arg : op.args)
                    if (arg.kind == K::value && arg.id() == 1)
                        fail(f.symbol);
            }
        }
    }
}
} // namespace hap::ir

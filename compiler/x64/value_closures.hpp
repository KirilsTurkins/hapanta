#pragma once

#include "x64/value_plan.hpp"

#include <algorithm>
#include <optional>

namespace hap::x64::value_code {
// An eliminated closure has no live identity. Every reference to the
// rule must be one of the selected expansions in this straight-line
// region. Captures retain the SSA identities of the original values.
class PrivateRules {
    using Id = ir::Id;
    using Arg = ir::Arg;
    using K = Arg::Kind;

    struct Rule {
        const ir::Function* body = nullptr;
        unsigned calls = 0;
        std::optional<std::vector<Arg>> captures;
    };
    const ir::Function& fn;
    std::vector<size_t> definitions, regions;
    std::vector<unsigned> reads;
    std::map<Id, Rule> candidates;

    bool any(const Arg& arg) const {
        return arg.kind == K::value && definitions.at(arg.id()) < fn.code.size() &&
               fn.code[definitions[arg.id()]].target == "hp_any";
    }

    // A form parameter is encoded as a signature record. Discard only
    // this exact, private chain of wildcards. A result law, a request,
    // a cell pattern or another user of any prefix prevents removal.
    bool signature(const ir::Instruction& rule, CallPattern pattern, size_t region,
                   std::vector<size_t>& remove) const {
        if (pattern == CallPattern::unary)
            return rule.target == "hp_rule_p" && any(rule.args[2]);
        if (pattern == CallPattern::binary)
            return rule.target == "hp_rule_pp" && any(rule.args[2]) && any(rule.args[4]);
        if (pattern != CallPattern::form_right && pattern != CallPattern::form_left)
            return guarded_pattern(pattern) && rule.target == "hp_rule_c";
        if (rule.target != "hp_function")
            return false;
        auto prefix = rule.args[2];
        auto field = [&](std::string_view expected) {
            if (prefix.kind != K::value || reads.at(prefix.id()) != 1)
                return false;
            const auto at = definitions.at(prefix.id());
            if (at >= fn.code.size() || regions[at] != region)
                return false;
            const auto& op = fn.code[at];
            if ((op.target != "hp_with" && op.target != "hp_append_field") || !any(op.args[1]) ||
                op.args[2].kind != K::string || op.args[2].text != expected)
                return false;
            remove.push_back(at);
            prefix = op.args[0];
            return true;
        };
        bool matched = pattern == CallPattern::form_right ? field("rform") && field("right")
                                                          : field("right") && field("lform") && field("left");
        return matched && prefix.kind == K::null;
    }

    std::optional<std::vector<Arg>> bind(Id id, const ir::Function& source, Steps& steps) const {
        const auto at = definitions.at(id);
        const auto& rule = fn.code[at];
        std::vector<size_t> remove{at};
        if (!signature(rule, source.parameters, regions[at], remove))
            return {};
        std::vector<Arg> bindings;
        auto prefix = rule.args[1];
        size_t width = 0;
        while (prefix.kind == K::value) {
            const auto index = definitions.at(prefix.id());
            if (index >= at || regions[index] != regions[at] || reads.at(prefix.id()) != 1)
                return {};
            const auto& slot = fn.code[index];
            if (slot.target != "hp_slot" || slot.args[1].kind != K::value ||
                slot.args[4].kind != K::immediate)
                return {};
            const auto descriptor = slot.args[4].bits;
            if (bindings.empty())
                width = descriptor >> 32;
            if (width > 32 || bindings.size() >= width || descriptor >> 32 != width ||
                uint32_t(descriptor) != width - bindings.size())
                return {};
            bindings.push_back(slot.args[1]);
            remove.push_back(index);
            prefix = slot.args[0];
        }
        if (prefix.kind != K::null || bindings.size() != width)
            return {};
        for (const auto& op : source.code)
            if (op.target == "hp_capture" && (op.args[1].bits >> 32) != width)
                return {};
        // No other instruction is removed, including argument evaluation,
        // checked arithmetic or a call between declaration and use.
        for (auto position : remove)
            steps[position] = Step(Step::Mode::skip, ir::Instruction{});
        std::reverse(bindings.begin(), bindings.end());
        return bindings;
    }

  public:
    PrivateRules(const ir::Function& body, Steps& steps)
        : fn(body), definitions(fn.values + 1, fn.code.size()), regions(fn.code.size()),
          reads(fn.values + 1) {
        size_t region = 0;
        for (size_t i = 0; i < fn.code.size(); ++i) {
            const auto& op = fn.code[i];
            if (op.result)
                definitions.at(op.result) = i;
            for (const auto& arg : op.args)
                if (arg.kind == K::value)
                    ++reads.at(arg.id());
            for (auto id : steps[i].inputs())
                ++reads.at(static_cast<uint8_t>(id));
            regions[i] = region;
            if (op.action != ir::Action::call || op.target == "hp_io_now" || op.target == "hp_call_now" ||
                op.target == "hp_recur")
                ++region;
        }
    }

    void select(size_t i, const ir::Function& source) {
        const auto& target = fn.code[i].args[0];
        if (target.kind != K::value)
            return;
        const auto at = definitions.at(target.id());
        if (at >= i || regions[at] != regions[i])
            return;
        const auto& address = fn.code[at].args[0];
        if (address.kind != K::address || address.text != source.symbol || address.bits)
            return;
        auto& item = candidates[target.id()];
        item.body = &source;
        ++item.calls;
    }

    void eliminate(Steps& steps) {
        for (auto& [id, rule] : candidates)
            if (rule.calls == reads.at(id))
                rule.captures = bind(id, *rule.body, steps);
    }

    const std::vector<Arg>* captures(const Arg& verb) const {
        if (verb.kind == K::value) {
            auto it = candidates.find(verb.id());
            if (it != candidates.end() && it->second.captures)
                return &*it->second.captures;
        }
        return nullptr;
    }
};
} // namespace hap::x64::value_code

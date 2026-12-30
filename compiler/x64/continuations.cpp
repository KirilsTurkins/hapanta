#include "x64/continuations.hpp"
#include "common/request_checkpoint.hpp"

#include <set>

namespace hap::x64 {
std::optional<Continuation> after_request(const ir::Function& fn, size_t position) {
    using namespace ir;
    const auto& call = fn.code.at(position);
    if (!call.result || position + 1 == fn.code.size() || fn.values > UINT8_MAX)
        return {};
    // The verified graph has only forward edges. All uses following
    // this cut must refer to arguments, restored values or definitions
    // in the suffix itself. Never pass a machine condition as a handle.
    std::set<std::string> targets;
    bool reachable = true;
    std::set<Id> inputs;
    unsigned parameters = 0;
    std::vector<bool> defined(fn.values + 1);
    defined[2] = defined[3] = defined[call.result] = true;
    Continuation result;
    result.symbol = fn.symbol + "$resume";
    result.start = position + 1;
    // The resumed call owns none of the consumed arguments. Bypass
    // this cleanup only on entry and restore the alias from the reply.
    const auto& cleanup = fn.code[result.start];
    if (cleanup.target == "hp_retire" && cleanup.args[0].kind == Arg::Kind::value &&
        cleanup.args[0].id() == call.result) {
        result.alias = cleanup.result;
        defined.at(result.alias) = true;
        ++result.start;
    }
    for (auto it = fn.code.begin() + result.start; it != fn.code.end(); ++it) {
        if (it->action == Action::label) {
            if (!targets.erase(it->target))
                continue;
            reachable = true;
        }
        if (!reachable)
            continue;
        if (it->action == Action::jump_if || it->action == Action::jump_unless)
            targets.insert(it->target);
        if (it->action == Action::finish)
            reachable = false;
        for (const auto& a : it->args) {
            if (a.kind == Arg::Kind::value && (a.id() == 2 || a.id() == 3))
                parameters |= 1u << (a.id() - 2);
            if (a.kind != Arg::Kind::value || !a.id() || defined.at(a.id()))
                continue;
            if (a.id() == 1 || (it->action != Action::call && it->action != Action::finish))
                return {};
            inputs.insert(a.id());
        }
        if (it->result)
            defined.at(it->result) = true;
    }
    if (inputs.size() > CheckpointMask::limit || !targets.empty() || reachable)
        return {};
    // The executing rule pins its immutable lexical environment.
    // On a decline we can restore indexed captures from that exact
    // environment. Ordinal zero denotes the original self binding.
    std::vector<std::pair<Id, uint32_t>> captures;
    for (size_t i = 0; i < position && !inputs.empty(); ++i) {
        const auto& op = fn.code[i];
        if (op.action != Action::call || !inputs.contains(op.result))
            continue;
        if (op.target == "hp_self")
            captures.emplace_back(op.result, 0);
        else if (op.target == "hp_capture" && op.args[0].kind == Arg::Kind::value && op.args[0].id() == 1 &&
                 op.args[1].kind == Arg::Kind::immediate) {
            const auto shape = op.args[1].bits;
            const auto ordinal = static_cast<uint32_t>(shape);
            if (!ordinal || ordinal > (shape >> 32))
                continue;
            captures.emplace_back(op.result, ordinal);
        } else
            continue;
        inputs.erase(op.result);
    }
    result.inputs = {CheckpointMask::encode(parameters, static_cast<unsigned>(captures.size())),
                     static_cast<char>(inputs.size()), static_cast<char>(call.result)};
    for (auto id : inputs) {
        result.inputs.push_back(static_cast<char>(id));
        result.destinations.push_back(id);
    }
    for (auto [id, ordinal] : captures) {
        result.inputs.append(reinterpret_cast<const char*>(&ordinal), sizeof(ordinal));
        result.destinations.push_back(id);
    }
    return result;
}
} // namespace hap::x64

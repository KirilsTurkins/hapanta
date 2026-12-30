#include "ir/coverage.hpp"
#include <algorithm>

namespace hap::ir {
namespace {
// Certify "all bytes in [0, value) have been written". A span extends
// such a prefix, a copy preserves it, and every assignment to a local
// must establish it. This is an induction over executed instructions.
// Lexical dominance supplies the initial value on every incoming path.
bool complete(const LoopPlan& p, unsigned result) {
    using S = ByteSpan::Kind;
    using enum LoopOp;
    auto port = p.inputs.size() + p.outputs[result].space;
    for (auto& s : p.spans)
        if ((s.reads() && s.src == port) || (s.dst == port && (s.kind == S::compare || s.run_codec())))
            return false;
    auto pointer = [&](LoopId id) {
        return id >= p.code.size() || (p.code[id].op == address && uint64_t(p.code[id].value) == port);
    };
    std::vector<std::vector<LoopId>> changes(p.code.size());
    std::vector<LoopId> pending;
    for (const auto& step : p.code) {
        // Adapters with implicit scratch slots and arbitrary accesses
        // through a pointer need a different proof.
        if (step.op == aggregate || step.op == successor || pointer(step.a) || pointer(step.b) ||
            pointer(step.c))
            return false;
        if (step.op == assign)
            changes[step.a].push_back(step.b);
        if (step.op == publish && step.value == result)
            pending.push_back(step.a);
    }
    if (pending.size() != 1)
        return false;
    std::vector<bool> visited(p.code.size());
    while (!pending.empty()) {
        auto id = pending.back();
        pending.pop_back();
        if (visited[id])
            continue;
        visited[id] = true;
        const auto& v = p.code[id];
        switch (v.op) {
        case literal:
            if (v.value)
                return false;
            break;
        case local:
            pending.insert(pending.end(), changes[id].begin(), changes[id].end());
            [[fallthrough]];
        case copy:
            pending.push_back(v.a);
            break;
        case choose:
            pending.push_back(v.b);
            pending.push_back(v.c);
            break;
        case span: {
            if (uint64_t(v.value) >= p.spans.size())
                return false;
            const auto& w = p.spans[size_t(v.value)];
            if (w.dst != port)
                return false;
            switch (w.kind) {
            case S::literal:
            case S::decimal:
            case S::fill:
                pending.push_back(v.a);
                break;
            case S::copy:
            case S::expand:
                pending.push_back(v.c);
                break;
            default:
                return false;
            }
            break;
        }
        default:
            return false;
        }
    }
    return true;
}
} // namespace

uint32_t written_prefixes(const LoopPlan& plan) {
    static_assert(loop::port_limit <= 32);
    if (plan.spans.empty() || plan.format.columns || plan.work.size() > loop::port_limit)
        return 0;
    uint32_t mask = 0;
    for (unsigned i = 0; i < plan.outputs.size(); ++i) {
        const auto& out = plan.outputs[i];
        if (out.type == loop::Element::u8 && out.space < plan.work.size() &&
            plan.work[out.space].type == loop::Element::u8 && complete(plan, i))
            mask |= uint32_t{1} << out.space;
    }
    return mask;
}
} // namespace hap::ir

#include "x64/value_requests.hpp"

namespace hap::x64::value_code {
using namespace ir;
using namespace rt::transient;
using K = Arg::Kind;

// A nested calculation may decline before a commit. A transfer
// returns a checked child reply on every path. Keep these cases
// separate so failure to publish a pure result can never replay a
// previously performed request. This proof runs before expansion.
RequestEntry request_entry(const Function& fn, const Steps& steps) {
    if (!fn.request || fn.code.empty() || fn.code.size() != steps.size() ||
        fn.code.back().action != Action::finish)
        return RequestEntry::general;
    bool returns = false, transfers = false;
    for (size_t i = 0; i < steps.size(); ++i) {
        const auto& op = fn.code[i];
        const auto& step = steps[i];
        if (step.continuation)
            return RequestEntry::general;
        switch (op.action) {
        case Action::jump_if:
        case Action::jump_unless:
        case Action::label:
            continue;
        case Action::exit_if:
        case Action::exit_unless:
            returns = true;
            continue;
        case Action::finish:
            if (!op.target.empty())
                return RequestEntry::general;
            returns = true;
            continue;
        case Action::call:
            break;
        }
        if (step.mode == Step::Mode::capture || step.mode == Step::Mode::alias ||
            step.mode == Step::Mode::constant || step.mode == Step::Mode::vector_literal)
            continue;
        if (step.mode != Step::Mode::invoke || step.entry != Step::Entry::dispatch)
            return RequestEntry::general;
        if (step.helper == "hp_local_forward") {
            // No label may enter the return from a different branch.
            // Every successful path after the commit is exactly this
            // return, with the original reply and no later work.
            if (op.target != "hp_call_now" || !op.result || i + 1 == steps.size())
                return RequestEntry::general;
            const auto& result = fn.code[i + 1];
            if (result.action != Action::finish || !result.target.empty() ||
                result.args[0].kind != K::value || result.args[0].id() != op.result ||
                steps[i + 1].continuation)
                return RequestEntry::general;
            transfers = true;
            ++i;
            continue;
        }
        // A selected true-only assertion consumes a call from the
        // existing depth budget but cannot call through to user code.
        if (step.helper != "hp_local_assert" && !call_info(step.helper).leaf)
            return RequestEntry::general;
    }
    if (transfers && returns)
        return RequestEntry::general;
    return transfers ? RequestEntry::transfer : RequestEntry::calculation;
}

// An unchanged argument list and a single immutable capture allow
// binding to collapse a chain of delegates. Still record the original
// performance site, which can differ even for identical callees.
std::string request_plan(const Function& fn, RequestEntry entry) {
    std::string plan{static_cast<char>(entry), '\0'};
    if (entry != RequestEntry::transfer || fn.code.size() != 3)
        return plan;
    const auto& capture = fn.code.front();
    const auto& call = fn.code[1];
    if (capture.target != "hp_capture" || capture.args[0].kind != K::value || capture.args[0].id() != 1 ||
        capture.args[1].kind != K::immediate || capture.args[1].bits != ((uint64_t{1} << 32) | 1) ||
        call.target != "hp_call_now" || call.args[0].kind != K::value ||
        call.args[0].id() != capture.result || call.args[2].kind != K::value || call.args[2].id() != 3 ||
        call.args[4].kind != K::string)
        return plan;
    if (call.args[1].kind == K::null)
        plan[RequestPlan::arity] = 1;
    else if (call.args[1].kind == K::value && call.args[1].id() == 2)
        plan[RequestPlan::arity] = 2;
    else
        return plan;
    plan += call.args[4].text;
    return plan;
}
} // namespace hap::x64::value_code

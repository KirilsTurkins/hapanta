#pragma once

#include "x64/value_plan.hpp"

namespace hap::x64::value_code {
// Inspect every use of a candidate before changing its representation.
// A move shares its source's uses. Captures stored in a group descriptor
// or a recovery checkpoint always require the original representation.
template <class Candidate, class Observe>
void inspect_uses(Steps& steps, std::span<const size_t> origins, std::map<size_t, Candidate>& pending,
                  Observe observe) {
    for (size_t i = 0; i < steps.size() && !pending.empty(); ++i) {
        auto& step = steps[i];
        for (auto hidden : step.inputs())
            pending.erase(origins[static_cast<uint8_t>(hidden)]);
        for (size_t k = 0; k < step.args.size(); ++k) {
            const auto& arg = step.args[k];
            if (arg.kind != ir::Arg::Kind::value || (!k && step.mode == Step::Mode::alias))
                continue;
            auto at = pending.find(origins[arg.id()]);
            if (at != pending.end() && !observe(at->second, i, k))
                pending.erase(at);
        }
    }
}
} // namespace hap::x64::value_code

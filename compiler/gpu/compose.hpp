#pragma once

#include "gpu/program.hpp"

#include <algorithm>
#include <array>

namespace hap::gpu {
// Intern a proven pure operation. Do this for both primitives and
// calls, so two uses of a named computation share its intermediates.
inline std::optional<Value> append(Map& map, Step step) {
    auto& code = map.steps;
    const auto found = std::ranges::find(code, step);
    if (found != code.end())
        return static_cast<Value>(first_result + (found - code.begin()));
    if (code.size() >= max_steps)
        return {};
    const auto id = static_cast<Value>(first_result + code.size());
    code.push_back(step);
    return id;
}

// Substitute caller values for a closed monad or dyad. Argument zero
// is the right argument. Preserve operand order, including subtraction,
// and every intermediate that can fault. The enclosing proof checks the
// complete graph and its input domain after all uses have been visited.
inline std::optional<Value> compose(Map& into, const Map& callee, std::span<const Value> args) {
    if (&into == &callee || into.lane != callee.lane || args.size() != callee.arity || args.size() > 2 ||
        !valid(callee))
        return {};
    const auto before = into.steps.size();
    std::array<Value, first_result + max_steps> remap{};
    for (size_t i = 0; i < args.size(); ++i) {
        if (args[i] >= first_result + before)
            return {};
        remap[i] = args[i];
    }
    size_t i = first_result;
    for (auto step : callee.steps) {
        step.source = remap[step.source];
        if (step.other != constant)
            step.other = remap[step.other];
        auto out = append(into, step);
        if (!out) {
            into.steps.resize(before);
            return {};
        }
        remap[i++] = *out;
    }
    return remap[i - 1];
}
} // namespace hap::gpu

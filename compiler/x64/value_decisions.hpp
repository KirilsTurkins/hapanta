#pragma once

#include "x64/value_plan.hpp"
#include "x64/byte_class.hpp"
#include <bit>

namespace hap::x64::value_code {
// An operation used only as a decision can keep its processor
// condition through scalar guards and negations. A checkpoint, an
// intervening calculation or any other observer requires the value.
inline bool test_only(const ir::Function& fn, Steps& steps, size_t i, const std::vector<size_t>& last,
                      const std::vector<bool>& saved) {
    using Mode = Step::Mode;
    using Action = ir::Action;
    using K = ir::Arg::Kind;
    auto& test = steps[i];
    uint8_t condition = test.condition;
    bool scalar = true;
    bool dynamic = false;
    switch (test.guarded.kind) {
    case Guarded::compare:
    case Guarded::byte_query:
    case Guarded::choices:
    case Guarded::identity:
        scalar = test.guarded.kind == Guarded::identity; // A comparison can also return a mask.
        condition = test.guarded.condition;
        break;
    case Guarded::empty:
        // Both answers are scalar. The descriptor fast path compares
        // the leading extent with zero. The full helper returns a flag.
        condition = test.args[2].bits ? 0x85 : 0x84;
        break;
    case Guarded::interval:
        condition = test.guarded.condition;
        break;
    case Guarded::logical:
        dynamic = test.helper == "hp_local_not";
        if (dynamic && !test.guarded.operand)
            return false; // Keep a known mask's descriptor check.
        scalar = !dynamic;
        condition = 0x85;
        break;
    case Guarded::byte_slice:
    case Guarded::spelling:
        condition = static_cast<uint8_t>(test.guarded.condition - 16); // SETcc to Jcc
        break;
    default:
        if (condition)
            break;
        if (test.mode != Mode::invoke || test.guarded.kind != Guarded::none ||
            (test.helper != "hp_local_not" && test.helper != "hp_local_guard"))
            return false;
        dynamic = true;
        scalar = test.helper == "hp_local_guard";
        condition = 0x85;
    }
    bool invert = false;
    auto id = fn.code[i].result;
    size_t cursor = i;
    for (;;) {
        const auto use = last[id];
        if (saved[id] || use <= cursor)
            return false;
        for (auto k = cursor + 1; k < use; ++k)
            if (steps[k].mode != Mode::skip)
                return false;
        auto& next = steps[use];
        auto input = [&](size_t operand) {
            return next.args[operand].kind == K::value && next.args[operand].id() == id;
        };
        const auto action = fn.code[use].action;
        if (action == Action::jump_if || action == Action::jump_unless || action == Action::exit_if ||
            action == Action::exit_unless) {
            if (!scalar || !input(0) || input(1))
                return false;
            for (auto k = i + 1; k < use; ++k) {
                steps[k].mode = Mode::skip;
                steps[k].guarded = {};
            }
            if (dynamic) {
                if (test.helper == "hp_local_not") {
                    // A flag is the only successful scalar input to
                    // negation. A vector stays a vector until the guard
                    // declines and the ordinary code diagnoses it.
                    test.helper = "hp_local_guard";
                    test.call = call_info(test.helper);
                    test.args = {test.args[1]};
                    invert = !invert;
                }
                test.guarded = {Guarded::truth};
            }
            if (test.byte_filter) {
                if (const auto* range = std::get_if<ByteClass>(&test.byte_filter->pattern);
                    range && range->length == 1) {
                    if (!range->first)
                        condition = 0x84;
                    else if (range->first == range->keep && std::has_single_bit(range->keep))
                        condition = 0x85;
                }
            }
            test.test_only = true;
            test.condition = condition;
            next.condition = condition ^ static_cast<uint8_t>(invert);
            return true;
        }
        if (next.mode == Mode::scalar && next.helper == "hp_local_guard" && input(0))
            scalar = true;
        else if ((next.mode == Mode::scalar || next.guarded.kind == Guarded::logical) &&
                 next.helper == "hp_local_not" && input(1))
            invert = !invert;
        else
            return false;
        cursor = use;
        id = fn.code[cursor].result;
    }
}
} // namespace hap::x64::value_code

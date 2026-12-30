#pragma once

#include "x64/value_plan.hpp"
#include "common/value_series.hpp"

namespace hap::x64::value_code {
// Recognize the entire equation. Matching the two final assignments
// alone would miss checks, earlier returns, or a changing callee.
inline Word closed_series(const ir::Function& fn, const Steps& steps) {
    using namespace ir;
    using namespace rt::transient;
    auto id = [](const Arg& arg) { return arg.kind == Arg::Kind::value ? arg.id() : 0; };
    if (fn.parameters != CallPattern::binary || steps.size() < 11 || !steps[steps.size() - 2].pure_tail())
        return 0;
    auto code = std::span(fn.code);
    auto plan = std::span(steps);
    if (steps.front().helper == "hp_local_countdown") {
        // plan() already verified the optional counted entry.
        code = code.subspan(2);
        plan = plan.subspan(2);
    }
    const auto n = code.size();
    if (n < 11 || n > 13 || code[0].target != "hp_self" || code[1].target != "hp_number" ||
        plan[1].literal != number_word(0))
        return 0;
    const auto& test = code[2];
    const bool same = test.target == "hp_same_guard";
    const size_t jump = same ? 3 : 4;
    if ((!same && (code[3].target != "hp_guard" || id(code[3].args[0]) != test.result)) ||
        code[jump].action != Action::jump_unless || id(code[jump].args[0]) != code[jump - 1].result ||
        code[jump + 1].action != Action::finish || code[jump + 2].action != Action::label ||
        code[jump + 2].target != code[jump].target)
        return 0;
    const auto state = id(code[jump + 1].args[0]);
    if (state != 2 && state != 3)
        return 0;
    const bool left = state == 3;
    const Id counter = left ? 2 : 3;
    const auto zero = code[1].result;
    const bool equal = same || test.target == "hp_equal";
    if (!((id(test.args[0]) == counter && id(test.args[1]) == zero && (equal || test.target == "hp_le")) ||
          (id(test.args[0]) == zero && id(test.args[1]) == counter && (equal || test.target == "hp_ge"))))
        return 0;

    // The two assignments may share the same literal one. Resolve
    // both use edges instead of assuming a particular instruction order.
    const auto& tail = code[n - 2];
    if (tail.target != "hp_recur" || id(tail.args[0]) != code[0].result ||
        code.back().action != Action::finish || id(code.back().args[0]) != tail.result)
        return 0;
    const auto decrement = id(tail.args[counter - 1]);
    const auto next = id(tail.args[state - 1]);
    const auto begin = jump + 3;
    auto literal = [&](Id value) -> Word {
        for (auto i = begin; i < n - 2; ++i)
            if (code[i].result == value && code[i].target == "hp_number" &&
                (plan[i].literal & mask) == number_tag)
                return plan[i].literal;
        return 0;
    };
    const Instruction* update = nullptr;
    Id one = 0;
    for (auto i = begin; i < n - 2; ++i) {
        const auto& op = code[i];
        if (op.action != Action::call)
            return 0;
        if (op.result == decrement && op.target == "hp_sub" && id(op.args[0]) == counter)
            one = id(op.args[1]);
        else if (op.result == next)
            update = &op;
        else if (op.target != "hp_number" || !literal(op.result))
            return 0;
    }
    if (!update || !one || literal(one) != number_word(1))
        return 0;
    const auto a = id(update->args[0]), b = id(update->args[1]);
    const bool drop = update->target == "hp_drop";
    const bool sub = update->target == "hp_sub";
    const bool add = update->target == "hp_add";
    Id amount;
    if ((add || drop) && b == state)
        amount = a;
    else if ((add || sub) && a == state)
        amount = b;
    else
        return 0;
    if (amount == counter) {
        const auto kind = drop ? Series::drop_triangle : Series::triangle;
        return Series::plan(kind, left, sub ? -1 : 1);
    }
    auto word = literal(amount);
    if (!word)
        return 0;
    const auto step = number_value(word);
    return Series::plan(drop ? Series::drop : Series::add, left, sub ? -step : step);
}
} // namespace hap::x64::value_code

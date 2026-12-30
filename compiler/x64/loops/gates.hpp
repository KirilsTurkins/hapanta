#pragma once
#include "x64/loops/facts.hpp"

namespace hap::x64::loops {
struct Gate {
    Id begin{}, tests{}, replacements{}, state{}, counter{}, end{};
    uint8_t skip{};
    explicit operator bool() const {
        return end != 0;
    }
};
// A conditional fold may replace one local from a second column and
// increment another. Recognize the actual data flow, including which
// arm leaves the state unchanged. A live intermediate cannot escape a
// structured range, as verified before instruction selection.
inline Gate conditional_updates(const ir::LoopPlan& plan, Id i) {
    using enum Op;
    const auto& code = plan.code;
    if (i + 9 >= code.size() || code[i].op != range)
        return {};
    auto test = code[i + 1], condition = code[i + 2], branch = code[i + 3];
    if (test.op != read || test.b != i || condition.op < equal || condition.op > ge || condition.a != i + 1 ||
        code[condition.b].op != local || branch.op != when || branch.a != i + 2)
        return {};
    bool on_false = code[i + 4].op == otherwise;
    auto first = i + 4 + unsigned(on_false);
    if (first + 5 >= code.size())
        return {};
    // The projected field names determine a traversal order. Follow
    // the two disjoint data dependencies in either order instead.
    Id load_id = first, add_id = first + 1;
    if (code[load_id].op == add)
        std::swap(load_id, add_id);
    auto replace = code[load_id], increment = code[add_id];
    if (replace.op != read || replace.b != i || increment.op != add || code[increment.a].op != local ||
        code[increment.b].op != literal || code[increment.b].value != 1 || increment.a == condition.b)
        return {};
    ir::LoopStep state{assign, condition.b, load_id}, counter{assign, increment.a, add_id};
    if (code[first + 2] == counter)
        std::swap(state, counter);
    if (code[first + 2] != state || code[first + 3] != counter)
        return {};
    auto close = first + 4;
    if (!on_false && code[close].op == otherwise)
        ++close;
    if (close + 1 >= code.size() || code[close].op != end || code[close + 1].op != next)
        return {};
    if (plan.element(unsigned(code[test.a].value)) != loop::Element::i32 ||
        plan.element(unsigned(code[replace.a].value)) != loop::Element::i32)
        return {};
    static constexpr uint8_t jumps[] = {0x84, 0x85, 0x8c, 0x8e, 0x8f, 0x8d};
    auto skip = jumps[unsigned(condition.op) - unsigned(equal)];
    return {i, test.a, replace.a, condition.b, increment.a, close + 1, uint8_t(skip ^ unsigned(!on_false))};
}
} // namespace hap::x64::loops

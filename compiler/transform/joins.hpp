#pragma once

#include "ir/program.hpp"

// Recognize reductions by the operations that reach the return. A call
// or an extra check anywhere in the equation keeps the original fold.
namespace hap::transform {
inline std::string join_plan(const ir::Function& body) {
    using namespace ir;
    const auto& c = body.code;
    const auto n = c.size();
    if (n < 2 || n > 7 || c.back().action != Action::finish || c.back().args[0].id() != c[n - 2].result)
        return {};
    for (size_t i = 0; i + 1 < n; ++i)
        if (c[i].action != Action::call)
            return {};
    auto join = [&](size_t i, Id a, Id b) {
        return c[i].target == "hp_join" && c[i].args[0].id() == a && c[i].args[1].id() == b;
    };
    if (n == 2 && join(0, 2, 3))
        return "plain";
    // Exactly two opens, one literal, two joins and one box. Follow
    // the values instead of assuming left-to-right evaluation order.
    if (n == 7 && c[5].target == "hp_box" && c[5].args[1].id() == c[4].result) {
        Id left = 0, right = 0;
        size_t delimiter = 0, inner = 0;
        for (size_t i = 0; i < 4; ++i) {
            const auto& op = c[i];
            if (op.target == "hp_open" && op.args[1].id() == 2)
                left = op.result;
            else if (op.target == "hp_open" && op.args[1].id() == 3)
                right = op.result;
            else if (op.target == "hp_text" && op.args[1].bits == 2)
                delimiter = i;
            else if (op.target == "hp_join")
                inner = i;
            else
                return {};
        }
        if (!left || !right || c[inner].target != "hp_join" || c[delimiter].target != "hp_text")
            return {};
        const auto middle = c[delimiter].result;
        const auto& sep = c[delimiter].args[0].text;
        if (sep.find('\0') == sep.npos && ((join(inner, middle, right) && join(4, left, c[inner].result)) ||
                                           (join(inner, left, middle) && join(4, c[inner].result, right))))
            return "bytes:" + sep;
    }
    if (n == 5 && c[0].target == "hp_open" && c[1].target == "hp_open" && c[3].target == "hp_box" &&
        c[3].args[1].id() == c[2].result) {
        const bool right = c[0].args[1].id() == 3;
        const auto& a = c[right ? 1 : 0];
        const auto& b = c[right ? 0 : 1];
        if (a.args[1].id() == 2 && b.args[1].id() == 3 && join(2, a.result, b.result))
            return "boxed";
    }
    if (n == 4 && ((join(1, c[0].result, 3) && join(2, 2, c[1].result)) ||
                   (join(1, 2, c[0].result) && join(2, c[1].result, 3)))) {
        if (c[0].target == "hp_field" && c[0].args[0].id() == 1)
            return "field:" + c[0].args[2].text;
        if (c[0].target == "hp_text" && !c[0].args[1].bits)
            return "text:" + c[0].args[0].text;
    }
    return {};
}
} // namespace hap::transform

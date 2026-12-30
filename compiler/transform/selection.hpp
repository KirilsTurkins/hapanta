#pragma once

#include "ir/program.hpp"
#include <optional>

namespace hap::transform {

inline std::optional<ir::Predicate> predicate(std::string_view op, bool reverse) {
    using P = ir::Predicate;
    if (op == "=" || op == "hp_equal")
        return P::equal;
    if (op == "≠" || op == "hp_ne")
        return P::ne;
    if (op == "<" || op == "hp_lt")
        return reverse ? P::gt : P::lt;
    if (op == "≤" || op == "hp_le")
        return reverse ? P::ge : P::le;
    if (op == ">" || op == "hp_gt")
        return reverse ? P::lt : P::gt;
    if (op == "≥" || op == "hp_ge")
        return reverse ? P::le : P::ge;
    return {};
}

struct Comparison {
    ir::Id data, threshold;
    ir::Predicate test;
    ir::Element type;
};

inline std::optional<Comparison> comparison(const ir::Function& fn, const ir::Instruction& op) {
    for (bool reverse : {false, true}) {
        auto test = predicate(op.target, reverse);
        if (!test)
            return {};
        const auto data = op.args[reverse ? 1 : 0].id(), limit = op.args[reverse ? 0 : 1].id();
        const auto x = fn.dense.find(data), t = fn.dense.find(limit);
        if (x != fn.dense.end() && t != fn.dense.end() && x->second.shape.size() == 1 &&
            t->second.shape.empty() && x->second.element == t->second.element)
            return Comparison{data, limit, *test, x->second.element};
    }
    return {};
}
void bitmaps(ir::Program&);
} // namespace hap::transform

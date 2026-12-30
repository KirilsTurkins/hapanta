#pragma once
#include "semantics/lower.hpp"

namespace hap::sem {
// Track disjoint single-field patterns as a set. An empty destination
// means that case was not a direct projection. The residual cannot
// shadow an explicit match. Any potential ambiguity ends the proof.
inline std::shared_ptr<const WidenCases> widening_cases(const Stmt& s, const ir::Function& fn) {
    if (s.left || s.effect)
        return {};
    if (s.right->kind == Syntax::residual)
        return std::make_shared<WidenCases>();
    if (s.right->kind != Syntax::record || s.right->labels.size() != 1)
        return {};
    const auto& field = s.right->labels.front();
    auto result = std::make_shared<WidenCases>();
    auto& label = (*result)[field];
    const auto& value = s.right->args.front();
    const auto& c = fn.code;
    if (value->kind == Syntax::name && value->text != "true" && value->text != "false" && c.size() == 5 &&
        c[0].target == "hp_field" && c[0].args[0].id() == 3 && c[0].args[2].text == field &&
        c[1].target == "hp_widen" && c[1].args[0].kind == ir::Arg::Kind::null &&
        c[1].args[1].id() == c[0].result && c[2].target == "hp_with" &&
        c[2].args[0].kind == ir::Arg::Kind::null && c[2].args[1].id() == c[1].result &&
        c[3].target == "hp_record" && c[3].args[0].id() == c[2].result && c[4].action == ir::Action::finish &&
        c[4].args[0].id() == c[3].result)
        label = c[2].args[2].text;
    return result;
}
inline std::shared_ptr<const WidenCases> widen_overloads(const Binding& left, const Binding& right) {
    if (!left.widenings || !right.widenings)
        return {};
    auto result = std::make_shared<WidenCases>(*left.widenings);
    for (const auto& item : *right.widenings)
        if (!result->insert(item).second)
            return {};
    return result;
}
} // namespace hap::sem

#pragma once
#include "ir/program.hpp"
#include <algorithm>
#include <span>

namespace hap::transform {
// Only the fallback operand of hp_convert_column can be ignored in a
// kernel proving that the conversion always succeeds. Keep the original
// function untouched for shape mismatches and ordinary execution.
class PackedBody {
    std::vector<ir::Instruction> filtered;

  public:
    std::span<const ir::Instruction> code;
    explicit PackedBody(const ir::Function& fn, bool helpers = false) : code(fn.code) {
        if ((!helpers || fn.word_helpers.empty()) &&
            !std::ranges::any_of(code, [](const auto& op) { return op.target == "hp_convert_column"; }))
            return;
        std::vector<bool> live(fn.values + 1);
        for (const auto& op : code)
            for (size_t j = 0; j < op.args.size(); ++j) {
                if ((j == 4 && op.target == "hp_convert_column") ||
                    (helpers && !j && op.target == "hp_call" && fn.word_helpers.contains(op.result)))
                    continue;
                const auto& a = op.args[j];
                if (a.kind == ir::Arg::Kind::value)
                    live.at(a.id()) = true;
            }
        for (const auto& op : code) {
            if (op.target == "hp_field" && op.args[0].id() == 1 && !live[op.result])
                continue;
            filtered.push_back(op);
        }
        code = filtered;
    }
};

// A lossless promotion in the source can expose .packed directly, or
// project the proved success arm of a lifted equation. Return the number
// of instructions following the target form.
inline size_t packed_value(std::span<const ir::Instruction> code, size_t i) {
    if (i + 1 >= code.size() || code[i].target != "hp_form")
        return 0;
    const auto& pack = code[i + 1];
    if (pack.action != ir::Action::call || pack.args[0].id() != code[i].result)
        return 0;
    if (pack.target == "hp_convert_column")
        return 1;
    if (pack.target != "hp_represent" || i + 2 >= code.size())
        return 0;
    const auto& field = code[i + 2];
    return field.action == ir::Action::call && field.target == "hp_field" &&
                   field.args[0].id() == pack.result && field.args[2].text == "packed"
               ? 2
               : 0;
}
} // namespace hap::transform

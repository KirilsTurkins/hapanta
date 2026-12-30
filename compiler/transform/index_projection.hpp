#pragma once
#include "ir/program.hpp"

namespace hap::transform {
// Look for the full continuation of an optional search. A hit returns
// a selected value, a miss is passed through. The ordinary instructions
// stay in place for other callables, key forms and invalid positions.
inline void index_projection(ir::Function& fn, ir::Program& program) {
    using namespace ir;
    auto& code = fn.code;
    const auto n = code.size();
    if (n < 8 || code.back().action != Action::finish)
        return;
    const auto& result = code[n - 2];
    const auto& tag = code[n - 3];
    const auto& select = code[n - 4];
    if (result.target != "hp_record" || code.back().args[0].id() != result.result ||
        tag.target != "hp_with" || tag.args[0].kind != Arg::Kind::null || tag.args[2].text != "found" ||
        result.args[0].id() != tag.result || tag.args[1].id() != select.result ||
        (select.target != "hp_select" && select.target != "hp_select_field") ||
        (select.target == "hp_select" && !select.args[2].text.empty()))
        return;
    size_t i = n - 4;
    Arg rows = select.args[0];
    std::string source;
    if (code[i - 1].target == "hp_field" && code[i - 1].result == rows.id()) {
        const auto& field = code[--i];
        rows = field.args[0];
        source = field.args[2].text;
    }
    if (i < 4)
        return;
    const auto& item = code[--i];
    const auto& branch = code[--i];
    const auto& check = code[--i];
    const auto& call = code[--i];
    if (item.target != "hp_expect_tag" || item.args[2].text != "found" ||
        item.result != select.args[1].id() || branch.action != Action::exit_unless ||
        check.target != "hp_tagged" || check.args[2].text != "found" || branch.args[0].id() != check.result ||
        call.target != "hp_call" || call.args[1].kind != Arg::Kind::null ||
        check.args[0].id() != call.result || branch.args[1].id() != call.result ||
        item.args[0].id() != call.result)
        return;
    Arg key = call.args[2];
    const bool boxed = i && code[i - 1].target == "hp_box" && code[i - 1].result == key.id();
    if (boxed)
        key = code[--i].args[1];
    // The projected rows, search function and needle must all be
    // available before the optional call, independent of its reply.
    for (size_t j = i; j < n - 1; ++j) {
        auto id = code[j].result;
        if (id && (rows.id() == id || key.id() == id || call.args[0].id() == id))
            return;
    }
    std::string plan = boxed ? "b" : "s";
    plan += source + ".";
    if (select.target == "hp_select_field")
        plan += select.args[2].text;
    const auto id = ++fn.values;
    Instruction fast{
        Action::call, id, "hp_index_value", {call.args[0], key, rows, Arg::str(std::move(plan))}};
    Instruction done{Action::exit_if, 0, {}, {Arg::value(id), Arg::value(id)}};
    code.insert(code.begin() + static_cast<ptrdiff_t>(i), {std::move(fast), std::move(done)});
    program.notes.push_back(fn.title + "  projected indexed lookup with ordered fallback");
}
} // namespace hap::transform

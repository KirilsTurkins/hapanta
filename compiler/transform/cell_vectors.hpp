#pragma once

#include "ir/program.hpp"

#include <algorithm>

namespace hap::transform {
// A builder advances exactly one row by appending one new cell. Accept
// only the complete recurrence, including the successful return arm,
// unmodified input, and a performed restart to the current equation.
inline void cell_vectors(ir::Function& fn, ir::Program& program) {
    using namespace ir;
    auto& p = fn.code;
    if (p.size() != 15 || p[0].target != "hp_self" || p[1].target != "hp_length" || p[1].args[1].id() != 2 ||
        p[2].target != "hp_length" || p[2].args[1].id() != 3 || p[3].target != "hp_equal" ||
        !((p[3].args[0].id() == p[1].result && p[3].args[1].id() == p[2].result) ||
          (p[3].args[0].id() == p[2].result && p[3].args[1].id() == p[1].result)) ||
        p[4].target != "hp_guard" || p[4].args[0].id() != p[3].result || p[5].action != Action::jump_unless ||
        p[5].args[0].id() != p[4].result || p[6].action != Action::finish || p[6].args[0].id() != 2 ||
        p[7].action != Action::label || p[5].target != p[7].target)
        return;
    if ((p[8].target != "hp_select_field" && !(p[8].target == "hp_select" && p[8].args[2].text.empty())) ||
        p[8].args[0].id() != 3 || p[8].args[1].id() != p[1].result || p[9].target != "hp_shared_now" ||
        p[9].args[0].kind != Arg::Kind::null || p[9].args[1].id() != p[8].result ||
        p[10].target != "hp_push" || p[10].args[0].kind != Arg::Kind::null ||
        p[10].args[1].id() != p[9].result || p[11].target != "hp_stack" ||
        p[11].args[0].id() != p[10].result || p[12].target != "hp_join" || p[12].args[0].id() != 2 ||
        p[12].args[1].id() != p[11].result || p[13].target != "hp_recur" ||
        p[13].args[0].id() != p[0].result || p[13].args[1].id() != p[12].result || p[13].args[2].id() != 3 ||
        p[13].args[4].kind != Arg::Kind::string || p[14].action != Action::finish ||
        p[14].args[0].id() != p[13].result)
        return;
    const auto out = ++fn.values;
    Instruction build{Action::call,
                      out,
                      "hp_cell_vector",
                      {Arg::value(2), Arg::value(3), Arg::value(p[0].result), p[8].args[2]}};
    Instruction done{Action::exit_if, 0, {}, {Arg::value(out), Arg::value(out)}};
    p.insert(p.begin() + 1, {std::move(build), std::move(done)});
    program.notes.push_back(fn.title + "  independent cell creation over a vector");
}

// A single-use read followed by a projection of its value can avoid
// materializing the revision. Keep both original operations and their
// sites as the fallback for forms, writes and malformed arguments.
inline void cell_reads(ir::Function& fn) {
    using namespace ir;
    if (std::none_of(fn.code.begin(), fn.code.end(), [](auto& op) { return op.target == "hp_shared_now"; }))
        return;
    std::vector<unsigned> users(fn.values + 1);
    std::vector<bool> unit(fn.values + 1);
    for (const auto& op : fn.code) {
        for (const auto& a : op.args)
            if (a.kind == Arg::Kind::value)
                ++users[a.id()];
        if (op.target == "hp_unit")
            unit[op.result] = true;
    }
    std::vector<Instruction> out;
    out.reserve(fn.code.size());
    for (auto& op : fn.code) {
        if (op.target == "hp_field" && op.args[2].text == "value" && !out.empty()) {
            const auto& read = out.back();
            if (read.target == "hp_shared_now" && read.args[0].kind == Arg::Kind::value &&
                unit[read.args[1].id()] && op.args[0].id() == read.result && users[read.result] == 1) {
                op.target = "hp_shared_value";
                op.args = {read.args[0], read.args[1], read.args[2], read.args[3], op.args[3]};
                out.pop_back();
            }
        }
        out.push_back(std::move(op));
    }
    fn.code = std::move(out);
}
} // namespace hap::transform

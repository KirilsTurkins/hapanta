#pragma once

#include "ir/program.hpp"

namespace hap::transform {
// Recognize a checked lookup in parallel ordered vectors. The first
// guard protects the subscript at the end of the keys. The second uses
// structural equality, including its signed-zero and NaN rules. Either
// miss returns the insertion position. A hit reads the other column.
inline void ordered_lookup(ir::Function& fn, ir::Program& program) {
    using namespace ir;
    const auto& p = fn.code;
    if (p.size() != 20 || (p[1].target != "hp_insert_up" && p[1].target != "hp_insert_down"))
        return;
    auto read = [&](size_t i) {
        return p[i].target == "hp_field" && p[i].args[0].id() == 2 &&
               p[i].args[2].kind == Arg::Kind::string && !p[i].args[2].text.empty();
    };
    auto pair = [&](size_t i, Id a, Id b) {
        auto x = p[i].args[0].id(), y = p[i].args[1].id();
        return (x == a && y == b) || (x == b && y == a);
    };
    auto returned = [&](size_t i, Id value) {
        return p[i].target == "hp_fields_1" && p[i].args[0].id() == value &&
               p[i + 1].action == Action::finish && p[i + 1].args[0].id() == p[i].result;
    };
    const auto pos = p[1].result;
    auto missing = [&](size_t i) {
        return p[i].target == "hp_guard" && p[i].args[0].id() == p[i - 1].result &&
               p[i + 1].action == Action::jump_unless && p[i + 1].args[0].id() == p[i].result &&
               returned(i + 2, pos) && p[i + 4].action == Action::label && p[i + 4].target == p[i + 1].target;
    };
    auto select = [&](size_t i, Id array) {
        return p[i].target == "hp_select" && p[i].args[0].id() == array && p[i].args[1].id() == pos &&
               p[i].args[2].text.empty();
    };
    if (!read(0) || p[1].args[0].id() != p[0].result || p[1].args[1].id() != 3 ||
        p[2].target != "hp_length" || p[2].args[1].id() != p[0].result || p[3].target != "hp_equal" ||
        !pair(3, pos, p[2].result) || !missing(4) || !select(9, p[0].result) ||
        p[10].target != "hp_different" || !pair(10, p[9].result, 3) || !missing(11) ||
        p[6].args[2].text != p[13].args[2].text || !read(16) || !select(17, p[16].result) ||
        !returned(18, p[17].result))
        return;
    auto fields =
        p[0].args[2].text + '\0' + p[16].args[2].text + '\0' + p[6].args[2].text + '\0' + p[18].args[2].text;
    const auto answer = ++fn.values;
    Instruction lookup{Action::call,
                       answer,
                       "hp_ordered_lookup",
                       {Arg::value(2), Arg::value(3), Arg::imm(p[1].target == "hp_insert_down"),
                        Arg::str(std::move(fields))}};
    Instruction done{Action::exit_if, 0, {}, {Arg::value(answer), Arg::value(answer)}};
    fn.code.insert(fn.code.begin(), {std::move(lookup), std::move(done)});
    program.notes.push_back(fn.title + "  ordered key selection with checked fallback");
}
} // namespace hap::transform

#pragma once
#include "semantics/lower.hpp"
#include "common/result_tags.hpp"

namespace hap::sem {
// The result law must guarantee that this arm accepts every numeric
// scalar. Alternatives with array-shaped cells require ordinary lifting.
inline bool packed_law(const E& x, std::string_view name, bool& found) {
    if (calls(x, "∪"))
        return packed_law(x->args[1], name, found) && packed_law(x->args[2], name, found);
    if (!x || x->kind != Syntax::record || x->labels.empty())
        return false;
    if (x->labels.size() == 1 && x->labels.front() == name && x->args.front()->kind == Syntax::wildcard)
        found = true;
    return true;
}

// Check data flow for a probe of a known success arm followed by a
// single tagged return. The second arm is still part of the proof.
inline bool packed_success(const std::vector<ir::Instruction>& p, std::string_view success) {
    using namespace ir;
    return p.size() >= 12 && p[1].target == "hp_text" && p[1].args[0].text == success && !p[1].args[1].bits &&
           p[2].target == "hp_probe" && p[2].args[0].id() == p[1].result &&
           p[2].args[1].id() == p[0].result && p[3].target == "hp_field" &&
           p[3].args[0].id() == p[2].result && p[3].args[2].text == "exists" && p[4].target == "hp_guard" &&
           p[4].args[0].id() == p[3].result && p[5].action == Action::jump_unless &&
           p[5].args[0].id() == p[4].result && p[6].target == "hp_field" &&
           p[6].args[0].id() == p[2].result && p[6].args[2].text == "value" && p[7].target == "hp_with" &&
           p[7].args[0].kind == Arg::Kind::null && p[7].args[1].id() == p[6].result &&
           p[8].target == "hp_record" && p[8].args[0].id() == p[7].result && p[9].action == Action::finish &&
           p[9].args[0].id() == p[8].result && p[10].action == Action::label && p[10].target == p[5].target;
}

// Prove a complete first arm, including data flow and valence. Only
// environment loads live outside this body. Failures still use the
// equation, with its own tags, laws and source locations.
inline std::string packed_tag(const Stmt& s, const Stmt* law, const ir::Function& fn) {
    if (s.effect || !law || !s.left || s.left->kind != Syntax::form_parameter || !calls(s.right, "∷") ||
        s.right->args[2]->kind != Syntax::wildcard || !calls(law->value, "∪") || fn.code.size() < 12)
        return {};
    const auto& p = fn.code;
    if (p[0].target != "hp_represent" || p[0].args[0].id() != 2 || p[0].args[1].id() != 3 ||
        !packed_success(p, "packed"))
        return {};
    const auto& name = p[7].args[2].text;
    bool found = false;
    if (!packed_law(law->value, name, found) || !found)
        return {};
    return name;
}

// A checked text decoder may rename both alternatives. Eliminate the
// intermediate records only when both branches pass through the original
// payloads. Keep the decoding site's location and the user's tag names.
inline std::string text_tags(const ir::Function& fn) {
    using namespace ir;
    const auto& p = fn.code;
    if (p.size() != 15 || p[0].target != "hp_utf8" || p[0].args[1].id() != 3)
        return {};
    const ResultTags tags{p[0].args[2].text};
    if (!packed_success(p, tags.success) || p[11].target != "hp_field" || p[11].args[0].id() != p[0].result ||
        p[11].args[2].text != tags.failure || p[12].target != "hp_with" ||
        p[12].args[0].kind != Arg::Kind::null || p[12].args[1].id() != p[11].result ||
        p[13].target != "hp_record" || p[13].args[0].id() != p[12].result || p[14].action != Action::finish ||
        p[14].args[0].id() != p[13].result || p[7].args[2].text == p[12].args[2].text)
        return {};
    return p[7].args[2].text + '\0' + p[12].args[2].text;
}

// Before lowering a cell into a recurrence, make adjacent projections
// explicit. This also leaves the original function accessible for replay.
inline void Builder::pack_columns() {
    if (pack_calls.empty())
        return;
    std::vector<unsigned> uses(fn.values + 1);
    for (const auto& op : fn.code)
        for (const auto& a : op.args)
            if (a.kind == Arg::Kind::value)
                ++uses.at(a.id());
    std::vector<ir::Instruction> code;
    code.reserve(fn.code.size());
    for (auto& op : fn.code) {
        if (op.target == "hp_field" && !code.empty() && code.back().target == "hp_call") {
            const auto& call = code.back();
            auto found = pack_calls.find(call.result);
            if (found != pack_calls.end() && uses.at(call.result) == 1 && op.args[0].id() == call.result &&
                op.args[2].text == found->second) {
                op.target = "hp_convert_column";
                op.args = {call.args[1], call.args[2], op.args[2], op.args[3], call.args[0], call.args[3]};
                code.pop_back();
                c.program.notes.push_back(fn.title + "  checked numeric projection into packed storage");
            }
        }
        code.push_back(std::move(op));
    }
    fn.code = std::move(code);
}
} // namespace hap::sem

#include "transform/optimize.hpp"
#include "ir/specialization.hpp"

#include <algorithm>
#include <set>

namespace hap::transform {
namespace {
using namespace ir;
using Names = std::set<std::string, std::less<>>;
using Environments = std::map<std::string, Names, std::less<>>;

bool captured(const Instruction& op) {
    return op.target == "hp_field" && op.args[0].kind == Arg::Kind::value && op.args[0].id() == 1;
}

// Do not infer removability from an unused result alone. An ordinary
// expression can fail, and a request can have observable effects. These
// are compiler-owned descriptors or total constant constructors.
bool removable(const Instruction& op, const std::vector<unsigned>& uses) {
    const auto& t = op.target;
    if (t == "hp_push")
        return !op.args[0].id() || uses.at(op.args[0].id()) == 1;
    return captured(op) || t == "hp_with" || t.starts_with("hp_rule_") || t == "hp_function" ||
           t == "hp_device_rule" || t == "hp_guarded_map" || t == "hp_specialize" || t == "hp_sum_kernel" || t == "hp_tree_kernel" ||
           t == "hp_matrix_kernel" || t == "hp_window_kernel" || t == "hp_index_rule" ||
           t == "hp_word_kernel" || t == "hp_countdown_kernel" || t == "hp_byte_kernel" ||
           t == "hp_column_rule" || t == "hp_column_map" || t == "hp_unit" || t == "hp_text" ||
           t == "hp_form" || t == "hp_flag" || t == "hp_any";
}

size_t trim(Function& f, Environments& needs) {
    std::vector<unsigned> uses(f.values + 1);
    std::vector<Instruction*> defs(f.values + 1);
    for (auto& op : f.code) {
        if (op.result)
            defs[op.result] = &op;
        for (auto& a : op.args)
            if (a.kind == Arg::Kind::value)
                ++uses[a.id()];
    }

    // Only rewire private chains built for a known function or test.
    // Unknown callee or shared environment means keep the original chain.
    for (auto& op : f.code) {
        if (op.target != "hp_function" && !op.target.starts_with("hp_rule_") && op.target != "hp_test")
            continue;
        const auto known = needs.find(op.args[0].text);
        if (known == needs.end())
            continue;
        auto link = &op.args[1];
        while (link->kind == Arg::Kind::value && uses[link->id()] == 1) {
            auto* field = defs[link->id()];
            if (!field || field->target != "hp_with")
                break;
            if (known->second.contains(field->args[2].text))
                link = &field->args[0];
            else
                *link = field->args[0];
        }
    }

    Names fields;
    bool escapes = false;
    std::vector<bool> live(f.values + 1);
    size_t removed = 0;
    for (auto it = f.code.rbegin(); it != f.code.rend(); ++it) {
        const auto& op = *it;
        if (op.action == Action::call && !live[op.result] && removable(op, uses)) {
            ++removed;
            continue;
        }
        live[op.result] = true;
        for (const auto& a : op.args)
            if (a.kind == Arg::Kind::value) {
                live[a.id()] = true;
                if (a.id() == 1) {
                    if (captured(op))
                        fields.insert(op.args[2].text);
                    else
                        escapes = true;
                }
            }
    }
    std::erase_if(f.code, [&](const Instruction& op) { return op.result && !live[op.result]; });
    if (!escapes)
        needs.emplace(f.symbol, std::move(fields));
    return removed;
}
} // namespace

void prune(ir::Program& program) {
    // The lowerer publishes nested bodies before their enclosing body.
    // This lets a dead capture disappear through several lexical scopes.
    Environments needs;
    size_t removed = 0;
    std::map<std::string, const Function*, std::less<>> bodies;
    std::vector<const Function*> work;
    Names reached;
    for (auto& f : program.functions) {
        removed += trim(f, needs);
        bodies.emplace(f.symbol, &f);
        if (f.visible) {
            work.push_back(&f);
            reached.insert(f.symbol);
        }
    }
    while (!work.empty()) {
        auto body = work.back();
        work.pop_back();
        for (const auto& op : body->code)
            for (const auto& a : op.args)
                if (a.kind == Arg::Kind::address && reached.insert(a.text).second) {
                    auto i = bodies.find(a.text);
                    if (i != bodies.end())
                        work.push_back(i->second);
                }
    }
    Names dead;
    for (const auto& k : program.devices)
        if (!reached.contains(k.symbol))
            dead.insert(k.symbol);
    std::erase_if(program.devices, [&](const auto& k) { return dead.contains(k.symbol); });
    for (const auto& s : program.specializations)
        if (!reached.contains(s->symbol))
            dead.insert(s->symbol);
    std::erase_if(program.specializations,[&](const auto& s){return dead.contains(s->symbol);});
    for (const auto& k : program.kernels)
        if (!k.visible && !reached.contains(k.symbol))
            dead.insert(k.symbol);
    for (const auto& k : program.recurrences)
        if (!k.visible && !reached.contains(k.symbol))
            dead.insert(k.symbol);
    for (const auto& k : program.byte_maps)
        if (!k.visible && !reached.contains(k.symbol))
            dead.insert(k.symbol);
    const auto unused =
        std::erase_if(program.functions, [&](const auto& f) { return !reached.contains(f.symbol); });
    std::erase_if(program.kernels, [&](const auto& k) { return dead.contains(k.symbol); });
    std::erase_if(program.recurrences, [&](const auto& k) { return dead.contains(k.symbol); });
    std::erase_if(program.byte_maps, [&](const auto& k) { return dead.contains(k.symbol); });
    std::erase_if(program.notes, [&](const auto& line) {
        const auto space = line.rfind(' ');
        return space != line.npos && dead.contains(std::string_view(line).substr(space + 1));
    });
    if (unused || !dead.empty() || removed)
        program.notes.push_back("Removed unused metadata calls=" + std::to_string(removed) + " functions=" +
                                std::to_string(unused) + " kernels=" + std::to_string(dead.size()));
}
} // namespace hap::transform

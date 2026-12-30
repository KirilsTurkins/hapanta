#include "transform/selection.hpp"
#include "transform/components.hpp"

namespace hap::transform {
namespace {
using namespace ir;
bool pair(std::string_view t) {
    return t == "hp_and" || t == "hp_or" || t == "hp_xor";
}
std::string_view consumer(const Function& f, const Instruction& op) {
    if (op.target == "hp_select" && op.args[2].text.empty()) {
        auto it = f.dense.find(op.args[0].id());
        if (it != f.dense.end() && it->second.shape.size() == 1)
            return "filter";
    }
    if (op.args[0].kind != Arg::Kind::null)
        return {};
    if (op.target == "hp_where")
        return "indices";
    if (op.target == "hp_where_count")
        return "count";
    if (op.target == "hp_fold_and" || op.target == "hp_tree_and")
        return "all";
    if (op.target == "hp_fold_or" || op.target == "hp_tree_or")
        return "any";
    if (op.target == "hp_fold_xor" || op.target == "hp_tree_xor")
        return "odd";
    return {};
}

// The one-consumer pass already fused local comparisons directly into
// their users. These remaining predicates can cross columns or have
// multiple consumers. Keep one bit per row only when every use allows it.
void pack(Function& f, Program& program) {
    std::vector<unsigned> uses(f.values + 1);
    std::vector<bool> packed(f.values + 1);
    const auto input = [&](const Arg& a) { return a.kind == Arg::Kind::value && packed[a.id()]; };
    bool found = false;
    for (const auto& op : f.code) {
        for (auto& a : op.args)
            if (a.kind == Arg::Kind::value)
                ++uses[a.id()];
        if (op.action != Action::call)
            continue;
        if (comparison(f, op) ||
            (input(op.args[1]) && (op.target == "hp_not" || (pair(op.target) && input(op.args[0]))))) {
            packed[op.result] = true;
            found = true;
        }
    }
    if (!found)
        return;
    Components components(f.values + 1);
    for (const auto& op : f.code) {
        for (size_t j = 0; j < op.args.size(); ++j) {
            const auto& a = op.args[j];
            if (!input(a))
                continue;
            if (packed[op.result] && j < 2)
                components.join(a.id(), op.result);
            else if (op.action == Action::call && j == 1 && !consumer(f, op).empty())
                components.consume(a.id());
            else
                components.escape(a.id());
        }
    }
    for (Id i = 1; i < packed.size(); ++i)
        if (packed[i] && !components.ready(i))
            packed[i] = false;

    std::vector<Instruction> out;
    unsigned builds = 0;
    for (auto& op : f.code) {
        if (packed[op.result]) {
            if (auto c = comparison(f, op)) {
                auto& k = program.kernels.emplace_back();
                k.type = c->type;
                k.algorithm = Algorithm::matches;
                k.symbol = "$bitmap_" + std::to_string(program.kernels.size());
                k.predicate = c->test;
                const auto type = k.type == Element::i32 ? "i32" : k.type == Element::f32 ? "f32" : "f64";
                op.target = std::string("hp_bitmap_build_") + type;
                op.args = {Arg::value(c->threshold), Arg::value(c->data), Arg::addr(k.symbol), op.args[3]};
                ++builds;
            } else {
                op.target.insert(3, "bitmap_");
                op.args[2] = {};
            }
        } else if (input(op.args[1])) {
            const auto use = consumer(f, op);
            op.target = std::string("hp_bitmap_") + std::string(use);
            if (use == "count" || use == "indices" || use == "filter")
                op.args[2] = {};
        } else if (!out.empty() && out.back().target == "hp_bitmap_filter" && uses[out.back().result] == 1 &&
                   op.args[0].kind == Arg::Kind::null && op.args[1].kind == Arg::Kind::value &&
                   op.args[1].id() == out.back().result && op.args[2].text.empty() &&
                   (op.target == "hp_length" || op.target == "hp_fold_add")) {
            auto& prev = out.back();
            if (op.target == "hp_length") {
                op.target = "hp_bitmap_tally";
                op.args = prev.args;
            } else {
                op.target = "hp_bitmap_sum";
                op.args = {prev.args[0], prev.args[1], prev.args[3], op.args[3]};
            }
            out.pop_back();
        }
        out.push_back(std::move(op));
    }
    f.code = std::move(out);
    if (builds)
        program.notes.push_back(f.title + "  packed " + std::to_string(builds) +
                                " predicates, one bit per row");
}
} // namespace
void bitmaps(Program& program) {
    for (auto& f : program.functions)
        pack(f, program);
}
} // namespace hap::transform

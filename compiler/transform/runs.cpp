#include "transform/optimize.hpp"

#include <algorithm>
#include "transform/components.hpp"

namespace hap::transform {
namespace {
using namespace ir;
enum class Domain { other, integer, rational, checked };

Domain numeric(const Function& f, Id id, size_t rank) {
    if (auto z = f.integers.find(id); z != f.integers.end() && z->second.size() == rank)
        return Domain::integer;
    if (auto x = f.dense.find(id);
        x != f.dense.end() && x->second.shape.size() == rank && x->second.element == Element::i32)
        return Domain::checked;
    return Domain::other;
}

// A repeated record vector used only through its fields can expand
// each requested column separately. A repeated text vector can pass
// counts directly to monadic each. Neither representation may escape.
void consumers(Function& f, Program& p) {
    enum class Use { plain, unseen, field, each };
    std::vector<Use> use(f.values + 1);
    for (const auto& op : f.code) {
        if (op.target == "hp_repeat" && !f.dense.contains(op.result) && !f.integers.contains(op.result))
            use[op.result] = Use::unseen;
        for (size_t j = 0; j < op.args.size(); ++j) {
            const auto& a = op.args[j];
            if (a.kind != Arg::Kind::value || use[a.id()] == Use::plain)
                continue;
            const auto next = j == 0 && op.target == "hp_field" ? Use::field
                              : j == 1 && op.target == "hp_each" && op.args[0].kind == Arg::Kind::null
                                  ? Use::each
                                  : Use::plain;
            auto& current = use[a.id()];
            if (current != next)
                current = current == Use::unseen ? next : Use::plain;
        }
    }
    for (auto& op : f.code) {
        if (op.target == "hp_repeat") {
            const auto which = use[op.result];
            if (which == Use::unseen || which == Use::plain)
                continue;
            op.target = which == Use::field ? "hp_repeat_records" : "hp_repeat_inputs";
            f.dense.erase(op.result);
            f.integers.erase(op.result);
            p.notes.push_back(f.title + (which == Use::field ? "  read fields before expanding records"
                                                             : "  pass repeat counts to monadic each"));
        } else if (op.target == "hp_field" && use[op.args[0].id()] == Use::field)
            op.target = "hp_repeat_field";
        else if (op.target == "hp_each" && use[op.args[1].id()] == Use::each)
            op.target = "hp_repeat_each";
    }
}

void compress(Function& f, Program& p) {
    Components components(f.values + 1);
    std::vector<Domain> domain(f.values + 1);
    std::vector<Id> rewrite(f.values + 1);
    for (const auto& op : f.code) {
        const auto id = op.result;
        const auto& t = op.target;
        auto input = [&](size_t i) { return op.args[i].kind == Arg::Kind::value ? op.args[i].id() : 0u; };
        const auto x = input(0), y = input(1);
        auto tracked = [&](Id i) { return domain[i] != Domain::other; };
        for (size_t j = 2; j < op.args.size(); ++j)
            if (tracked(input(j)))
                components.escape(input(j));
        if (!tracked(x) && !tracked(y)) {
            if (t == "hp_repeat" && (domain[id] = numeric(f, id, 1)) != Domain::other)
                rewrite[id] = id;
            continue;
        }
        const auto first = tracked(x) ? x : y;
        const auto kind = domain[first];
        const bool check = tracked(x) && !tracked(y) && t == "hp_check";
        const bool unary = !x && (t == "hp_neg" || t == "hp_abs");
        const auto compatible = [&](Id i) {
            const auto arg = tracked(i) ? domain[i] : numeric(f, i, 0);
            return arg != Domain::other && (arg == Domain::checked) == (kind == Domain::checked);
        };
        const bool binary = (t == "hp_add" || t == "hp_sub" || t == "hp_mul" ||
                             (t == "hp_div" && kind != Domain::checked) || t == "hp_min" || t == "hp_max") &&
                            compatible(x) && compatible(y);
        if (check || unary || binary) {
            if (tracked(x))
                components.join(x, id);
            if (tracked(y))
                components.join(y, id);
            domain[id] = t == "hp_div" || domain[x] == Domain::rational || domain[y] == Domain::rational
                             ? Domain::rational
                             : kind;
            rewrite[id] = id;
        } else if (tracked(y) && !tracked(x) &&
                   ((t == "hp_length" || t == "hp_shape") || t == "hp_fold_add" || t == "hp_fold_min" ||
                    t == "hp_fold_max" || (t == "hp_tree_add" && kind != Domain::checked && !x))) {
            components.consume(y);
            rewrite[id] = y;
        } else {
            if (tracked(x))
                components.escape(x);
            if (tracked(y))
                components.escape(y);
        }
    }
    unsigned compressed = 0;
    for (auto& op : f.code) {
        if (!rewrite[op.result] || !components.ready(rewrite[op.result]))
            continue;
        if (op.target == "hp_repeat")
            ++compressed;
        op.target.insert(3, "run_");
        if (domain[op.result] != Domain::other) {
            f.dense.erase(op.result);
            f.integers.erase(op.result);
        }
    }
    if (compressed)
        p.notes.push_back(f.title + "  weighted reduction over " + std::to_string(compressed) +
                          " replication source(s), retaining run boundaries");
}
} // namespace
void runs(ir::Program& p) {
    for (auto& f : p.functions) {
        if (std::ranges::none_of(f.code, [](const auto& op) { return op.target == "hp_repeat"; }))
            continue;
        compress(f, p);
        consumers(f, p);
    }
}
} // namespace hap::transform

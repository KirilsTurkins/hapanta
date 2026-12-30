#include "transform/optimize.hpp"

#include <algorithm>
#include <map>

namespace hap::transform {
namespace {
using namespace ir;
using Key = std::pair<Id, bool>;

bool grade(const std::string& t) {
    return t == "hp_up" || t == "hp_down";
}
bool sorted(const std::string& t) {
    return t == "hp_order_up" || t == "hp_order_down";
}
Key key(const Instruction& op) {
    return {op.args[1].id(), op.target == "hp_down" || op.target == "hp_order_down"};
}

// The ascending grade of a permutation is its inverse. Looking up
// only a few ranks needs two counts per position and no sorted data.
// A descending outer grade reads that inverse from the opposite end.
void rank_queries(Function& f, Program& program) {
    if (f.dense.empty() ||
        std::none_of(f.code.begin(), f.code.end(), [](const auto& op) { return grade(op.target); }))
        return;
    std::vector<std::vector<Instruction*>> uses(f.values + 1);
    std::vector<bool> erased(f.values + 1);
    for (auto& op : f.code)
        for (const auto& a : op.args)
            if (a.kind == Arg::Kind::value)
                uses[a.id()].push_back(&op);
    for (auto& order : f.code) {
        if (!grade(order.target) || uses[order.result].size() != 1 || erased[order.result])
            continue;
        auto& ranks = *uses[order.result].front();
        if (!grade(ranks.target))
            continue;
        const auto keys = order.args[1];
        const auto type = f.dense.find(keys.id());
        if (type == f.dense.end() || type->second.shape.size() != 1)
            continue;
        // Bound total passes over the keys across all consumers. An
        // escaping, shared, or open-ended order keeps the full plan.
        constexpr size_t limit = 8;
        size_t count = 0;
        for (const auto* read : uses[ranks.result]) {
            auto index = f.integers.find(read->args[1].id());
            if (read->target != "hp_select" || read->args[0].id() != ranks.result ||
                !read->args[2].text.empty() || index == f.integers.end() || index->second.size() > 1) {
                count = limit + 1;
                break;
            }
            const auto width = index->second.empty() ? 1 : index->second[0].length;
            if (width > limit - count) {
                count = limit + 1;
                break;
            }
            count += width;
        }
        if (!count || count > limit)
            continue;

        auto comparison = [&](Predicate test) {
            auto& k = program.kernels.emplace_back();
            k.type = type->second.element;
            k.algorithm = Algorithm::count;
            k.predicate = test;
            k.symbol = "$rank_" + std::to_string(program.kernels.size());
            return Arg::addr(k.symbol);
        };
        const bool down = order.target == "hp_down";
        const auto before = comparison(down ? Predicate::ge : Predicate::le);
        const auto after = comparison(down ? Predicate::gt : Predicate::lt);
        const auto kind = type->second.element;
        const std::string suffix = kind == Element::i32 ? "i32" : kind == Element::f32 ? "f32" : "f64";
        const auto reverse = ranks.target == "hp_down";
        // Keep key validation at the first grade and each index check
        // at its own selection. Reads can be separated by other calls.
        order.target = "hp_grade_length";
        erased[ranks.result] = true;
        for (auto* read : uses[ranks.result]) {
            read->target = (reverse ? "hp_rank_at_back_" : "hp_rank_at_") + suffix;
            read->args[0] = keys;
            read->args[2] = before;
            read->args[4] = after;
        }
        program.notes.push_back(f.title + "  stable rank by counting, " + std::to_string(count) +
                                (count == 1 ? " position" : " positions"));
    }
    std::erase_if(f.code, [&](const auto& op) { return erased[op.result]; });
}

void orders(Function& f, Program& program) {
    // Only keep native indices if no user can observe their representation.
    // Preserve the sites of key validation and each separate indexing step.
    std::vector<unsigned> uses(f.values + 1);
    std::vector<bool> internal(f.values + 1, true);
    std::map<Key, unsigned> repeats;
    for (const auto& op : f.code) {
        if (sorted(op.target) || grade(op.target))
            ++repeats[key(op)];
        for (size_t j = 0; j < op.args.size(); ++j) {
            const auto& a = op.args[j];
            if (a.kind != Arg::Kind::value)
                continue;
            ++uses[a.id()];
            const auto select = op.target == "hp_select" && j < 2;
            const auto query = j == 1 && (grade(op.target) || op.target == "hp_length");
            if (op.action != Action::call || !(select || query))
                internal[a.id()] = false;
        }
    }
    if (repeats.empty())
        return;
    std::vector<Instruction> out;
    // Fold summaries of a complete permutation. The first grade must
    // still reject unordered keys even if it no longer sorts them.
    for (auto& op : f.code) {
        if (!out.empty() && grade(out.back().target) && uses[out.back().result] == 1 &&
            op.args[0].kind == Arg::Kind::null && op.args[1].kind == Arg::Kind::value &&
            op.args[1].id() == out.back().result && op.args[2].text.empty() &&
            (op.target == "hp_length" || op.target == "hp_fold_add" || op.target == "hp_tree_add")) {
            op.target = op.target == "hp_length" ? "hp_grade_length" : "hp_grade_sum";
            do {
                op.args = out.back().args;
                out.pop_back();
            } while (!out.empty() && grade(out.back().target) && uses[out.back().result] == 1 &&
                     op.args[1].id() == out.back().result);
            op.args[2] = {};
            internal[op.args[1].id()] = false;
            program.notes.push_back(f.title + "  permutation summary without sorting");
        }
        out.push_back(std::move(op));
    }
    f.code.clear();
    std::vector<Id> indices(f.values + 1);
    std::map<Key, Id> plans;
    for (auto& op : out) {
        const auto src = op.args[1].kind == Arg::Kind::value ? indices[op.args[1].id()] : 0;
        const auto data = op.args[0].kind == Arg::Kind::value ? indices[op.args[0].id()] : 0;
        if (op.action != Action::call)
            plans.clear();
        else if (data) {
            op.target = src ? "hp_perm_compose" : "hp_perm_read";
            op.args[0] = Arg::value(data);
            if (src)
                op.args[1] = Arg::value(src);
            program.notes.push_back(f.title + "  read positions without an exact index vector");
        } else if (src) {
            op.args[1] = Arg::value(src);
            if (op.target == "hp_select")
                op.target = "hp_perm_gather";
            else {
                if (grade(op.target)) {
                    const bool ascending = op.target == "hp_up";
                    if (uses[op.result] && internal[op.result]) {
                        indices[op.result] = op.result;
                        op.target = ascending ? "hp_perm_inverse" : "hp_perm_reversed_inverse";
                    } else
                        op.target = ascending ? "hp_rank_up" : "hp_rank_down";
                    program.notes.push_back(f.title + "  inverse permutation without a second grade");
                } else
                    op.target = "hp_perm_length";
                op.args[2] = {};
            }
        } else if ((grade(op.target) && uses[op.result] && internal[op.result]) ||
                   (sorted(op.target) && repeats.at(key(op)) > 1)) {
            const auto id = key(op);
            auto& plan = plans[id];
            const bool gather = sorted(op.target);
            if (!plan) {
                plan = gather ? ++f.values : op.result;
                const auto site = op.args[gather ? 2 : 3];
                f.code.push_back({Action::call,
                                  plan,
                                  id.second ? "hp_perm_down" : "hp_perm_up",
                                  {Arg{}, op.args[1], Arg{}, site}});
                program.notes.push_back(f.title + "  native stable permutation");
            } else
                program.notes.push_back(f.title + "  shared stable permutation");
            if (!gather) {
                indices[op.result] = plan;
                continue;
            }
            op.target = "hp_perm_gather";
            op.args[1] = Arg::value(plan);
            op.args[2] = Arg::str("");
        }
        f.code.push_back(std::move(op));
    }
}

// A gather followed only by a take may avoid copying unused rows.
// Run first for permutations so the sort can also use its bounds,
// and again after range analysis to recognize affine selections.
void bounded_gathers(Function& f, Program& program, bool permutations) {
    auto eligible = [=](const Instruction& op) {
        if (permutations)
            return op.target == "hp_perm_gather";
        return op.target == "hp_select" || (op.target == "hp_sample_gather" && op.args[2].text.empty());
    };
    if (std::none_of(f.code.begin(), f.code.end(), eligible))
        return;
    std::vector<unsigned> uses(f.values + 1);
    std::vector<size_t> definition(f.values + 1), last(f.values + 1);
    for (size_t i = 0; i < f.code.size(); ++i) {
        const auto& op = f.code[i];
        definition[op.result] = i;
        for (const auto& a : op.args)
            if (a.kind == Arg::Kind::value) {
                ++uses[a.id()];
                last[a.id()] = i;
            }
    }
    std::vector<bool> moved(f.values + 1);
    std::vector<Instruction> code;
    code.reserve(f.code.size());
    for (size_t i = 0; i < f.code.size(); ++i) {
        auto& op = f.code[i];
        if (moved[op.result])
            continue;
        if (eligible(op) && uses[op.result] == 1) {
            const auto& take = f.code[last[op.result]];
            if (take.target == "hp_take" && take.args[1].id() == op.result &&
                take.args[0].kind == Arg::Kind::value) {
                const auto amount = take.args[0].id();
                const auto pos = definition[amount];
                // An existing argument can be used as a hint. Only a
                // total integer literal may move ahead of its original
                // location. Keep take itself for count diagnostics.
                if (pos > i && uses[amount] == 1 && f.code[pos].target == "hp_number" &&
                    f.code[pos].args[2].text == "ℤ") {
                    moved[amount] = true;
                    code.push_back(std::move(f.code[pos]));
                }
                if (amount <= 3 || pos < i || moved[amount]) {
                    if (op.target == "hp_sample_gather") {
                        // An implicit first axis leaves the third ABI
                        // argument free. The fifth holds the full length.
                        op.target = "hp_sample_take_rows";
                        op.args[2] = take.args[0];
                        program.notes.push_back(f.title + "  bounded affine gather");
                    } else {
                        op.target = permutations ? "hp_perm_take" : "hp_take_rows";
                        op.args[4] = take.args[0];
                        program.notes.push_back(f.title + (permutations
                                                               ? "  bounded gather from a shared permutation"
                                                               : "  bounded row selection"));
                    }
                }
            }
        }
        code.push_back(std::move(op));
    }
    f.code = std::move(code);
}

// Prepare just the two ends of a shared grade if every use is a
// bounded column read or a request for its length. Both count hints
// must be available at the grade. Pure integer literals can move up.
void bounded_orders(Function& f, Program& program) {
    if (std::none_of(f.code.begin(), f.code.end(),
                     [](const auto& op) { return op.target == "hp_perm_take"; }))
        return;
    struct Limits {
        bool eligible = false;
        Id first = 0, second = 0;
        void add(Id id) {
            if (!first || first == id)
                first = id;
            else if (!second || second == id)
                second = id;
            else
                eligible = false;
        }
    };
    std::vector<Limits> bounds(f.values + 1);
    std::vector<size_t> definition(f.values + 1);
    for (size_t i = 0; i < f.code.size(); ++i) {
        const auto& op = f.code[i];
        definition[op.result] = i;
        bounds[op.result].eligible = op.target == "hp_perm_up" || op.target == "hp_perm_down";
        for (size_t j = 0; j < op.args.size(); ++j) {
            const auto& arg = op.args[j];
            if (arg.kind != Arg::Kind::value)
                continue;
            auto& limit = bounds[arg.id()];
            if (!limit.eligible)
                continue;
            if (j == 1 && op.target == "hp_perm_take")
                limit.add(op.args[4].id());
            else if (j != 1 || op.target != "hp_perm_length")
                limit.eligible = false;
        }
    }
    std::vector<bool> moved(f.values + 1);
    std::vector<Instruction> code;
    code.reserve(f.code.size());
    for (size_t i = 0; i < f.code.size(); ++i) {
        auto& op = f.code[i];
        if (moved[op.result])
            continue;
        const auto& limit = bounds[op.result];
        auto available = [&](Id id) {
            if (id <= 3 || moved[id] || definition[id] < i)
                return true;
            const auto& source = f.code[definition[id]];
            return source.target == "hp_number" && source.args[2].text == "ℤ";
        };
        if (limit.eligible && limit.first && available(limit.first) && available(limit.second)) {
            for (auto id : {limit.first, limit.second}) {
                if (id <= 3 || moved[id] || definition[id] < i)
                    continue;
                code.push_back(std::move(f.code[definition[id]]));
                moved[id] = true;
            }
            op.target = op.target == "hp_perm_up" ? "hp_perm_ends_up" : "hp_perm_ends_down";
            op.args[0] = Arg::value(limit.first);
            if (limit.second)
                op.args[2] = Arg::value(limit.second);
            program.notes.push_back(f.title + "  shared partial grade with bounded column reads");
        }
        code.push_back(std::move(op));
    }
    f.code = std::move(code);
}
} // namespace
void ordering(ir::Program& program) {
    for (auto& f : program.functions) {
        rank_queries(f, program);
        orders(f, program);
        bounded_gathers(f, program, true);
        bounded_orders(f, program);
    }
}
void bounded_reads(ir::Program& program) {
    for (auto& f : program.functions)
        bounded_gathers(f, program, false);
}
} // namespace hap::transform

#include "transform/optimize.hpp"

#include <algorithm>
#include <stdexcept>

namespace hap::transform {
namespace {
using namespace ir;

// Once a rank-two sum has removed one axis, no output permutation
// remains. Reuse normal axis lowering so an earlier subtraction or
// square can stay inside the loop. Scans still need transposed writes.
bool remap_sum(const Function& f, Id source, Instruction& op) {
    if (op.target != "hp_fold_add" || op.args[0].kind != Arg::Kind::null)
        return false;
    const auto it = f.dense.find(source);
    if (it == f.dense.end() || it->second.element == Element::i32)
        return false;
    const auto& shape = it->second.shape;
    if (shape.empty() || shape.size() > 2)
        return false;
    try {
        const auto axis = axis_index(Shape(shape.rbegin(), shape.rend()), op.args[2].text);
        const auto original = shape.size() - 1 - axis;
        op.args[2] = Arg::str(named(shape) ? shape[original].name : std::to_string(original));
        return true;
    } catch (const std::invalid_argument&) {
        return false;
    }
}

// Only consume an adjacent, single-use permutation. A literal count or
// seed can intervene because arguments are evaluated right to left.
// Keep the original site for any rank check that remains necessary.
void structural(Function& f, Program& program) {
    std::vector<unsigned> uses(f.values + 1);
    std::vector<Id> alias(f.values + 1);
    for (const auto& op : f.code)
        for (const auto& arg : op.args)
            if (arg.kind == Arg::Kind::value)
                ++uses[arg.id()];
    std::vector<Instruction> out;
    out.reserve(f.code.size());
    auto note = [&](const char* description) { program.notes.push_back(f.title + "  " + description); };
    for (auto& op : f.code) {
        for (auto& arg : op.args)
            if (arg.kind == Arg::Kind::value && alias[arg.id()])
                arg = Arg::value(alias[arg.id()]);
        if (op.action != Action::call || op.args[1].kind != Arg::Kind::value || uses[op.args[1].id()] != 1 ||
            out.empty()) {
            out.push_back(std::move(op));
            continue;
        }
        // Adjacent dynamic permutations can share a single traversal.
        // A packed literal on the left has no observable evaluation.
        const bool permuting = op.target == "hp_permute" || op.target == "hp_transpose";
        const bool packed_order = op.target == "hp_permute" && out.size() > 1 &&
                                  out.back().target == "hp_array_literal" &&
                                  op.args[0].id() == out.back().result;
        auto& move = out[out.size() - 1 - size_t(packed_order)];
        if (move.result == op.args[1].id() &&
            (move.target == "hp_permute" || move.target == "hp_transpose")) {
            const bool dynamic = move.target == "hp_permute";
            if (permuting && (dynamic || op.target == "hp_permute")) {
                auto sites = move.args[3].text + '\0' + op.args[3].text;
                op.args = {move.args[0], move.args[1], op.args[0], Arg::str(std::move(sites))};
                op.target = "hp_permute_twice";
                if (packed_order)
                    std::swap(move, out.back());
                out.pop_back();
                out.push_back(std::move(op));
                note("composed axis orders in one traversal");
                continue;
            }
            if (op.target == "hp_axes" ||
                (dynamic && (op.target == "hp_shape" || op.target == "hp_length"))) {
                op.target.insert(3, "permuted_");
                op.args = {move.args[0], move.args[1], move.args[3], op.args[3]};
                out.pop_back();
                out.push_back(std::move(op));
                note("validated axis metadata without a permutation");
                continue;
            }
        }
        const bool slicing = op.target == "hp_take" || op.target == "hp_drop";
        const bool reduction = op.target.starts_with("hp_fold_") || op.target.starts_with("hp_tree_") ||
                               op.target.starts_with("hp_scan_");
        const auto& type = out.back().args[2].text;
        const bool seed = reduction && (type == "f32" || type == "f64" || type == "i32" || type == "ℤ");
        const bool literal = (seed || (slicing && type == "ℤ")) && op.args[0].kind == Arg::Kind::value &&
                             out.back().result == op.args[0].id() && out.back().target == "hp_number" &&
                             out.size() > 1;
        auto& producer = out[out.size() - 1 - size_t(literal)];
        if (producer.result == op.args[1].id() && producer.args[1].kind == Arg::Kind::value) {
            const auto source = producer.args[1];
            const bool shape = op.target == "hp_shape" || op.target == "hp_length";
            if (producer.target == "hp_transpose") {
                if (op.target == "hp_transpose") {
                    alias[op.result] = source.id();
                    uses[source.id()] = uses[source.id()] - 1 + uses[op.result];
                    out.pop_back();
                    note("cancelled two transposes");
                    continue;
                }
                if (shape || reduction) {
                    if (!remap_sum(f, source.id(), op))
                        op.target.insert(3, "transposed_");
                    op.args[1] = source;
                    if (literal)
                        std::swap(producer, out.back());
                    out.pop_back();
                    note(shape ? "transpose metadata only" : "transposed reduction without a copy");
                }
            } else if (producer.target == "hp_reverse") {
                if (op.target == "hp_reverse") {
                    op.target = "hp_checked_array";
                    op.args = producer.args;
                    out.pop_back();
                    note("cancelled two reversals with rank check");
                } else if (shape) {
                    producer.target = "hp_checked_array";
                    note("reverse metadata only");
                } else if (slicing) {
                    op.target += "_reversed";
                    op.args[1] = source;
                    op.args[2] = producer.args[3];
                    if (literal)
                        std::swap(producer, out.back());
                    out.pop_back();
                    note("reversed slice without a full reversal");
                }
            }
        }
        out.push_back(std::move(op));
    }
    f.code = std::move(out);
}
} // namespace

void structural(ir::Program& program) {
    for (auto& f : program.functions)
        structural(f, program);
}
// An exact quotient used only to recover one axis can be computed in
// machine words once the two run-time dimensions are known. Do this
// after larger buffer fusions have had a chance to remove the reshape.
void block_shapes(ir::Program& program) {
    for (auto& f : program.functions) {
        std::vector<unsigned> users(f.values + 1);
        for (auto& op : f.code)
            for (auto& a : op.args)
                if (a.kind == Arg::Kind::value)
                    ++users[a.id()];
        std::vector<Instruction> out;
        for (auto& op : f.code) {
            if (op.target == "hp_reshape" && out.size() >= 6) {
                auto p = out.data() + out.size() - 6;
                auto width = p[1].args[1];
                const auto extent = p[2].result;
                const auto first = p[3].args[1].id(), second = p[4].args[1].id();
                const bool rows = first == extent && second == width.id();
                const bool columns = first == width.id() && second == extent;
                if ((rows || columns) && width.kind == Arg::Kind::value && p[0].target == "hp_length" &&
                    p[0].args[1].id() == op.args[1].id() && p[1].target == "hp_div" &&
                    p[1].args[0].id() == p[0].result && p[2].target == "hp_floor" &&
                    p[2].args[1].id() == p[1].result && p[3].target == "hp_push" &&
                    p[3].args[0].kind == Arg::Kind::null && p[4].target == "hp_push" &&
                    p[4].args[0].id() == p[3].result && p[5].target == "hp_stack" &&
                    p[5].args[0].id() == p[4].result && p[5].args[1].bits == 1 &&
                    op.args[0].id() == p[5].result &&
                    std::all_of(p, p + 6, [&](auto& step) { return users[step.result] == 1; })) {
                    std::string sites;
                    for (int i = 0; i < 6; ++i)
                        sites += p[i].args[3].text + '\0';
                    sites += op.args[3].text;
                    op.target = "hp_block_shape";
                    op.args = {width, op.args[1], Arg::imm(columns), Arg::str(std::move(sites))};
                    out.resize(out.size() - 6);
                    program.notes.push_back(f.title + "  derive matrix shape from vector length");
                }
            }
            out.push_back(std::move(op));
        }
        f.code = std::move(out);
    }
}

// Run after matrix kernel selection. A checked product must keep
// its exact first failure. Only floats enter this triangular schedule.
void gram_matrices(ir::Program& program) {
    for (auto& f : program.functions) {
        std::vector<unsigned> uses(f.values + 1);
        for (const auto& op : f.code)
            for (const auto& arg : op.args)
                if (arg.kind == Arg::Kind::value)
                    ++uses[arg.id()];
        std::vector<Instruction> out;
        out.reserve(f.code.size());
        for (auto& op : f.code) {
            if (!out.empty() && out.back().target == "hp_transpose" &&
                (op.target == "hp_dense_matrix_f32" || op.target == "hp_dense_matrix_f64")) {
                const auto& t = out.back();
                const auto source = t.args[1].id();
                const auto matrix = [&](Id id) {
                    const auto type = f.dense.find(id);
                    return type != f.dense.end() && type->second.shape.size() == 2;
                };
                if (matrix(source) && uses[t.result] == 1) {
                    if (op.args[1].id() == t.result && matrix(op.args[0].id())) {
                        const bool same = op.args[0].id() == source;
                        op.target.replace(9, 6, same ? "gram" : "cross");
                        op.args[1] = Arg::value(source);
                        out.pop_back();
                        program.notes.push_back(f.title + (same ? "  symmetric Gram matrix with packed panels"
                                                                : "  row products with packed transpose"));
                    } else if (op.args[0].id() == t.result && op.args[1].id() == source) {
                        op.target.replace(9, 6, "column_gram");
                        op.args[0] = op.args[1];
                        out.pop_back();
                        program.notes.push_back(f.title +
                                                "  symmetric column Gram matrix with packed panels");
                    }
                }
            }
            out.push_back(std::move(op));
        }
        f.code = std::move(out);
    }
}
} // namespace hap::transform

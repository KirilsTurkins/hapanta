#include "transform/optimize.hpp"
#include "common/contraction.hpp"

namespace hap::transform {
namespace {
using namespace ir;
// Consume only adjacent, unobserved, rank-one reversals. In an
// exact dot product either input can run backwards. Two reversals
// cancel. Never swap the operands used for agreement diagnostics.
unsigned reversed(const Function& f, Instruction& product, const std::vector<unsigned>& uses,
                  std::vector<Instruction>& code) {
    auto vector = [&](const Arg& x) {
        const auto it = f.integers.find(x.id());
        return x.kind == Arg::Kind::value && it != f.integers.end() && it->second.size() == 1;
    };
    if (!vector(product.args[0]) || !vector(product.args[1]))
        return 0;
    unsigned count = 0;
    while (!code.empty()) {
        const auto& op = code.back();
        if (op.target != "hp_reverse" || uses[op.result] != 1 || op.args[0].kind != Arg::Kind::null ||
            !vector(op.args[1]))
            break;
        if (op.result == product.args[0].id())
            product.args[0] = op.args[1];
        else if (op.result == product.args[1].id())
            product.args[1] = op.args[1];
        else
            break;
        ++count;
        code.pop_back();
    }
    return count;
}
bool arrays(const Function& f, Id a, Id b) {
    auto x = f.integers.find(a), y = f.integers.find(b);
    if (x != f.integers.end() && y != f.integers.end())
        return contraction_plan::bounded(x->second, y->second, true);
    auto l = f.dense.find(a), r = f.dense.find(b);
    return l != f.dense.end() && r != f.dense.end() && l->second.element == Element::i32 &&
           r->second.element == Element::i32 &&
           contraction_plan::bounded(l->second.shape, r->second.shape, false);
}
} // namespace
void integer_products(ir::Program& program) {
    for (auto& f : program.functions) {
        std::vector<unsigned> uses(f.values + 1);
        for (auto& op : f.code)
            for (auto& arg : op.args)
                if (arg.kind == Arg::Kind::value)
                    ++uses.at(arg.id());
        std::vector<Instruction> out;
        out.reserve(f.code.size());
        for (auto& op : f.code) {
            if (op.target == "hp_contract" && arrays(f, op.args[0].id(), op.args[1].id())) {
                // A private kernel. Only the range-checking boundary may
                // enter it, including when both factors have exact type.
                auto& k = program.kernels.emplace_back();
                k.type = Element::i32;
                k.algorithm = Algorithm::bounded_matrix;
                k.symbol = "$bounded_" + std::to_string(program.kernels.size());
                op.target = "hp_bounded_matrix";
                op.args[2] = Arg::addr(k.symbol);
                program.notes.push_back(f.title + "  integer contraction with range proof → " + k.symbol);
            } else if ((op.target == "hp_fold_add" || op.target == "hp_tree_add") &&
                       op.args[0].kind == Arg::Kind::null && !out.empty()) {
                const auto& expr = out.back();
                const auto x = f.integers.find(expr.args[0].id()), y = f.integers.find(expr.args[1].id());
                const bool division = expr.target == "hp_div" && x != f.integers.end() &&
                                      !x->second.empty() && y != f.integers.end() && y->second.empty();
                if ((expr.target == "hp_mul" || division) && expr.result == op.args[1].id() &&
                    uses[expr.result] == 1 && x != f.integers.end() && y != f.integers.end()) {
                    // Zero division and shape agreement can still fail.
                    // Preserve the component's site separately from the fold.
                    op.target = division ? "hp_quotient_total" : "hp_integer_products";
                    op.args[0] = expr.args[0];
                    op.args[1] = expr.args[1];
                    op.args[4] = expr.args[3];
                    out.pop_back();
                    program.notes.push_back(f.title +
                                            (division ? "  one exact division per total"
                                                      : "  exact multiply and sum without a product array"));
                }
            }
            if (op.target == "hp_integer_products" || op.target == "hp_contract") {
                const auto count = reversed(f, op, uses, out);
                if (count) {
                    if (count % 2)
                        op.target =
                            op.target == "hp_contract" ? "hp_reverse_contract" : "hp_reverse_products";
                    program.notes.push_back(f.title + "  exact dot without " + std::to_string(count) +
                                            (count == 1 ? " reversal" : " reversals"));
                }
            }
            out.push_back(std::move(op));
        }
        f.code = std::move(out);
    }
}
} // namespace hap::transform

#include "transform/optimize.hpp"
#include "transform/selection.hpp"

#include <algorithm>
#include <stdexcept>

namespace hap::transform {
namespace {
using namespace ir;
using Block = std::vector<Instruction>;
bool unary_fold(const Instruction& op, Id id) {
    return op.args[0].kind == Arg::Kind::null && op.args[1].kind == Arg::Kind::value &&
           op.args[1].id() == id && op.args[2].kind == Arg::Kind::string;
}
std::optional<size_t> axis(const Outer& table, const Instruction& op, Id source) {
    if (!unary_fold(op, source))
        return {};
    try {
        return axis_index(table.axes, op.args[2].text);
    } catch (const std::invalid_argument&) {
        return {};
    }
}

// Reverse the predicate when the reduced vector was on the right.
// Numeric equality differs from the identity relation used by ∊.
std::string quantifier(const Outer& table, const Instruction& fold, bool reverse) {
    const auto test = predicate(table.primitive, reverse);
    if (!test)
        return {};
    using Q = Predicate;
    const auto& t = fold.target;
    std::string mode;
    if (t == "hp_fold_and" || t == "hp_tree_and")
        mode = "all";
    if (t == "hp_fold_or" || t == "hp_tree_or")
        mode = "any";
    if (t == "hp_fold_xor" && (*test == Q::equal || *test == Q::ne))
        mode = "odd";
    if (mode.empty())
        return {};
    constexpr const char* names[]{"eq", "ne", "lt", "le", "gt", "ge"};
    return mode + names[static_cast<size_t>(*test)];
}

bool discharge(const Outer& table, Instruction& producer, const Instruction& fold, Program& p,
               const Function& f) {
    const auto which = axis(table, fold, producer.result);
    if (!which)
        return false;
    const bool reverse = *which == 1;
    auto mode = quantifier(table, fold, reverse);
    if (!mode.empty()) {
        producer.target = "hp_quantified";
        p.notes.push_back(f.title + "  quantified comparison " + mode + " without outer table");
    } else if (table.input == "ℤ" && (fold.target == "hp_fold_add" || fold.target == "hp_tree_add")) {
        if (table.primitive == "×")
            mode = "mul";
        if (table.primitive == "+")
            mode = "add";
        if (table.primitive == "-")
            mode = reverse ? "rsub" : "sub";
        if (mode.empty())
            return false;
        producer.target = "hp_exact_outer_sum";
        p.notes.push_back(f.title + "  exact distributive sum without outer table");
    } else
        return false;
    if (reverse)
        std::swap(producer.args[0], producer.args[1]);
    producer.args[2] = Arg::str(mode);
    producer.result = fold.result;
    return true;
}

std::optional<Term> continuation(const Instruction& op, Id id, unsigned value, unsigned uses) {
    if (op.args[1].kind != Arg::Kind::value || op.args[1].id() != id)
        return {};
    if (uses == 1 && op.args[0].kind == Arg::Kind::null) {
        if (op.target == "hp_abs")
            return Term{Op::abs, value};
        if (op.target == "hp_root")
            return Term{Op::root, value};
        if (op.target == "hp_neg")
            return Term{Op::neg, value};
    }
    if (uses == 2 && op.args[0].kind == Arg::Kind::value && op.args[0].id() == id && op.target == "hp_mul")
        return Term{Op::mul, value, value};
    return {};
}

// A typed outer product is a scalar broadcast across each row. When
// followed by a lone ordered sum, each column stays in a register from
// the first pair to the last. Keep shared tables available to all users.
void products(Function& f, Program& p) {
    if (f.outer.empty())
        return;
    std::vector<unsigned> uses(f.values + 1);
    for (const auto& op : f.code)
        for (const auto& arg : op.args)
            if (arg.kind == Arg::Kind::value)
                ++uses[arg.id()];
    Block out;
    out.reserve(f.code.size());
    for (size_t i = 0; i < f.code.size(); ++i) {
        auto& current = out.emplace_back(std::move(f.code[i]));
        auto proof = f.outer.find(current.result);
        if (proof == f.outer.end() || current.target != "hp_outer")
            continue;
        const auto& table = proof->second;
        if (i + 1 < f.code.size() && uses[current.result] == 1 &&
            discharge(table, current, f.code[i + 1], p, f)) {
            ++i;
            continue;
        }
        if (table.input != "f32" && table.input != "f64")
            continue;
        Op op;
        if (table.primitive == "+")
            op = Op::add;
        else if (table.primitive == "-")
            op = Op::sub;
        else if (table.primitive == "×")
            op = Op::mul;
        else if (table.primitive == "÷")
            op = Op::div;
        else
            continue;
        Kernel k;
        k.type = table.input == "f32" ? Element::f32 : Element::f64;
        k.symbol = "$outer_" + std::to_string(p.kernels.size());
        k.broadcast = true;
        k.nodes = {{Op::left}, {Op::right}, {op, 0, 1}};
        k.result = 2;
        while (i + 1 < f.code.size() && k.nodes.size() < 32) {
            const auto term = continuation(f.code[i + 1], current.result, k.result, uses[current.result]);
            if (!term)
                break;
            k.result = static_cast<unsigned>(k.nodes.size());
            k.nodes.push_back(*term);
            current.result = f.code[++i].result;
        }
        if (uses[current.result] == 1 && i + 1 < f.code.size() && f.code[i + 1].target == "hp_fold_add") {
            if (const auto which = axis(table, f.code[i + 1], current.result)) {
                if (*which == 1) {
                    std::swap(current.args[0], current.args[1]);
                    std::swap(k.nodes[2].a, k.nodes[2].b);
                }
                k.algorithm = Algorithm::outer_sum;
                current.result = f.code[++i].result;
            }
        }
        const bool sum = k.algorithm == Algorithm::outer_sum;
        current.target = (sum ? "hp_outer_sum_" : "hp_outer_map_") + table.input;
        current.args[2] = Arg::addr(k.symbol);
        k.sites.resize(k.nodes.size());
        p.notes.push_back(f.title +
                          (sum ? "  ordered sum without outer table → " : "  outer product by row → ") +
                          k.symbol);
        p.kernels.push_back(std::move(k));
    }
    f.code = std::move(out);
}
} // namespace
void outer_products(ir::Program& program) {
    for (auto& f : program.functions)
        products(f, program);
}
} // namespace hap::transform

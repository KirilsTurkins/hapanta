#include "ir/specialization.hpp"
#include "transform/flow.hpp"

namespace hap::transform {
namespace {
using namespace flow;

bool erase_cost(Edge change, Edge current, Edge indices, const Bodies& bodies) {
    if (!change.is("hp_call") || change[1] || !change[0].is("hp_function") || change[0][1] || change[0][2] ||
        !change[2].is("hp_select") || change[2][0] != current || change[2][1] != indices ||
        !change[2].op().args[2].text.empty())
        return false;
    Body reducer(*bodies.at(change[0].op().args[0].text));
    auto product = reducer.result();
    return product.is("hp_mul") && product.other(reducer[3]).number(0);
}

bool extent(Edge count, const Body& root, const Frontier& plan) {
    if (plan.extent.valid())
        return count.input(root) == plan.extent;
    return count.is("hp_length") && count[1].input(root) == plan.columns;
}

bool costs(Edge cost, const Body& root, const Body& step, const Bodies& bodies, Frontier& plan) {
    if (!cost.is("hp_update_at") || !cost[0].is("hp_where") || !cost[1].is("hp_repeat") ||
        !singleton(cost[1][1].op(), 1) || !erase_cost(cost[2], cost[1], cost[0], bodies))
        return false;
    const auto test = cost[0][1];
    if (!test.is("hp_equal"))
        return false;
    plan.columns = test.other(step[3]).input(root);
    return plan.columns.valid() && extent(cost[1][0].single(), root, plan);
}

// On column j the diagonal candidate adds 0 or 1 to previous[j-1].
// The vertical candidate adds 1 to previous[j]. The prefix minimum of
// base[j]-j, shifted back by j, supplies the horizontal unit edge.
bool recurrence(Edge initial, const Body& root, const Body& step, const Bodies& bodies, Frontier& plan) {
    auto result = step.result();
    auto scan = result.other(initial);
    if (!result.is("hp_add") || !scan.is("hp_scan_min") || scan[0] || !scan.op().args[2].text.empty() ||
        !scan[1].is("hp_sub") || scan[1][1] != initial)
        return false;
    auto base = scan[1][0];
    Edge first;
    if (!base.is("hp_join") || !offset(base[0].single(), 1, first) || !first.is("hp_select") ||
        !first.op().args[2].text.empty() || first[0] != step[2] || !first[1].number(0) ||
        !base[1].is("hp_min"))
        return false;
    for (auto order : {0, 1}) {
        const auto diagonal = base[1][order];
        Edge vertical;
        if (!offset(base[1][1 - order], 1, vertical) || !vertical.is("hp_drop") || !vertical[0].number(1) ||
            vertical[1] != step[2] || !diagonal.is("hp_add"))
            continue;
        for (auto drop : {0, 1}) {
            auto shifted = diagonal[drop];
            if (shifted.is("hp_drop") && shifted[0].number(-1) && shifted[1] == step[2] &&
                costs(diagonal[1 - drop], root, step, bodies, plan))
                return true;
        }
    }
    return false;
}

std::optional<Frontier> recognize(const Function& f, const Bodies& bodies) {
    Body root(f);
    const auto select = root.result();
    if (!select.is("hp_select") || !select.op().args[2].text.empty())
        return {};
    const auto fold = select[0];
    if (!fold.is("hp_fold") || !f.direct_folds.contains(fold.id) || !fold[0].is("hp_iota") ||
        !fold[2].is("hp_with") || fold[2][0] || fold[2].op().args[2].text != "verb")
        return {};
    auto rule = fold[2][1];
    if (!rule.is("hp_rule_pp") || !rule[2].is("hp_any") || !rule[4].is("hp_any") ||
        rule.op().args[0].text != f.direct_folds.at(fold.id))
        return {};
    Frontier plan;
    plan.rows = fold[1].input(root);
    Edge n;
    if (!plan.rows.valid() || !offset(fold[0][1], 1, n))
        return {};
    plan.extent = n.input(root);
    Body step(*bodies.at(rule.op().args[0].text), rule[1]);
    if (step.fn.parameters != Function::Parameters::binary || !step.complete ||
        !recurrence(fold[0], root, step, bodies, plan) || !extent(n, root, plan) ||
        !extent(select[1], root, plan))
        return {};
    return plan;
}
} // namespace

void frontiers(ir::Program& program) {
    Bodies bodies;
    for (const auto& f : program.functions)
        bodies.emplace(f.symbol, &f);
    for (auto& f : program.functions) {
        if (f.direct_folds.empty() || f.visible || f.code.size() > 128)
            continue;
        if (auto plan = recognize(f, bodies)) {
            const auto symbol = f.symbol + "$frontier";
            program.notes.push_back(f.title + "  unit-cost prefix minimum over equality masks " + symbol);
            auto left = plan->dyad() ? Arg::value(2) : Arg{};
            specialize(program, f, 0, {symbol, *plan}, left, Arg::value(3), f.code.front().args[3]);
        }
    }
}
} // namespace hap::transform

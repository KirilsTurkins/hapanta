#pragma once
#include "ir/program.hpp"
#include "ir/row_transform.hpp"
#include "ir/frontier.hpp"
#include "ir/cyclic_count.hpp"
#include "ir/modular_sum.hpp"
#include "ir/product_norm.hpp"
#include "ir/ordered_edits.hpp"
#include "ir/loop.hpp"
#include "ir/order.hpp"
#include "ir/statistics.hpp"

#include <variant>

namespace hap::ir {
// A separately verified native function can finish the current equation.
// A failed precondition returns null and resumes at its original source.
struct Specialization {
    std::string symbol;
    std::variant<RowTransform, Frontier, CyclicCount, ModularSum, ProductNorm, Statistics, Order, LoopPlan, OrderedEdits>
        kernel;
    const char* entry() const {
        return std::visit([](const auto& k) { return k.entry; }, kernel);
    }
    uint64_t layout() const {
        return std::visit([](const auto& k) { return k.layout(); }, kernel);
    }
    bool valid() const {
        return std::visit([](const auto& k) { return k.valid(); }, kernel);
    }
    bool dyad() const {
        return std::visit([](const auto& k) { return k.dyad(); }, kernel);
    }
    std::string metadata() const {
        return std::visit([](const auto& k) { return k.metadata(); }, kernel);
    }
};

inline void specialize(Program& p, Function& f, size_t pos, Specialization plan, Arg left, Arg right,
                       Arg site) {
    const auto id = ++f.values;
    Instruction attempt{
        Action::call, id, plan.entry(), {left, right, Arg::addr(plan.symbol), site, Arg::imm(plan.layout())}};
    if (auto info = plan.metadata(); !info.empty())
        attempt.args[5] = Arg::str(std::move(info));
    Instruction done{Action::exit_if, 0, {}, {Arg::value(id), Arg::value(id)}};
    f.code.insert(f.code.begin() + static_cast<ptrdiff_t>(pos), {attempt, done});
    p.specializations.push_back(std::make_shared<const Specialization>(std::move(plan)));
}
} // namespace hap::ir

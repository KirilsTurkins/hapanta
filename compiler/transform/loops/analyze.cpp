#include "transform/loops/terms.hpp"
#include "transform/loops/pipeline.hpp"
#include "transform/loops/composition.hpp"
#include "transform/optimize.hpp"

namespace hap::transform::loops {
LoopPlan Analysis::prove(const Scope& root) {
    require(std::ranges::any_of(root.fn->code, [](auto& op) {
        return op.target == "hp_fold" || op.target == "hp_iterate" || op.target == "hp_fold_add" ||
               op.target == "hp_text_join" || op.target == "hp_where" || op.target == "hp_each" ||
               op.target == "hp_rank" || op.target == "hp_decode" || op.target == "hp_take" ||
               op.target == "hp_drop";
    }));
    if (std::ranges::any_of(root.fn->code, [](auto& op) {
            return op.target == "hp_pack_bytes" || op.target == "hp_rank" || op.target == "hp_decode" ||
                   op.target == "hp_take" || op.target == "hp_drop";
        }))
        input_type = Type::u8;
    auto answer = body(root, {}, argument({2, {}}), argument({3, {}}));
    require(bool(answer));
    if (is(answer, Kind::report) || is(answer, Kind::bytes)) {
        emit.table(answer->data, answer->ref, answer->format);
    } else if (is(answer, Kind::record)) {
        for (auto& [key, field] : answer->fields)
            publish(field, key);
    } else
        publish(answer);
    require(loops > 0);
    auto plan = emit.finish(&queues);
    if (plan.aggregates.empty() &&
        std::ranges::any_of(plan.outputs, [](const auto& x) { return x.space != loop::port_limit; }))
        plan.description = "native vector result";
    if (revisions)
        plan.description =
            (bindings ? "bound function, " : "") + std::to_string(revisions) + " private vector states";
    if (paths)
        plan.description += ", " + std::to_string(paths) + " reversible paths";
    combine_maps(plan);
    if (paths)
        simplify(plan);
    for (auto& path : accessed)
        require(std::ranges::any_of(plan.inputs, [&](auto& input) { return path == input.source; }));
    return plan;
}
} // namespace hap::transform::loops
namespace hap::transform {
void native_loops(ir::Program& program) {
    loops::composition::Library library;
    equations::analyze<ir::LoopPlan>(
        program, "loop",
        [&](auto& graph, auto& root) {
            auto plan = library.match(graph, root);
            loops::conserve(plan);
            return plan;
        },
        [](auto& plan) {
            if (!plan.description.empty())
                return plan.description;
            if (!plan.aggregates.empty())
                return std::string(plan.aggregates.front().name());
            return "checked native loop, " + std::to_string(plan.inputs.size()) + " inputs, " +
                   std::to_string(plan.outputs.size()) + " results, " + std::to_string(plan.code.size() - 1) +
                   " steps";
        });
}
} // namespace hap::transform

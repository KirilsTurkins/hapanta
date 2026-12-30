#include "x64/generate.hpp"
#include "gpu/emit.hpp"
#include "ir/specialization.hpp"
#include "x64/imports.hpp"
#include "x64/moments.hpp"
#include "x64/methods.hpp"
#include "x64/values.hpp"

#include <algorithm>
#include <set>

namespace hap::x64 {
unsigned emit_host_map(obj::Image&, const std::string&, const gpu::Map&, Target, Report&);
void emit_exact_line(obj::Image&, const std::string&, bool, Report&);
void emit_native(obj::Image&, const std::string&, const ir::RowTransform&, Target, Report&);
void emit_native(obj::Image&, const std::string&, const ir::Frontier&, Target, Report&);
void emit_native(obj::Image&, const std::string&, const ir::CyclicCount&, Target, Report&);
void emit_native(obj::Image&, const std::string&, const ir::ModularSum&, Target, Report&);
void emit_native(obj::Image&, const std::string&, const ir::ProductNorm&, Target, Report&);
void emit_native(obj::Image&, const std::string&, const ir::Statistics&, Target, Report&);
void emit_native(obj::Image&, const std::string&, const ir::Order&, Target, Report&);
void emit_native(obj::Image&, const std::string&, const ir::LoopPlan&, Target, Report&);
void emit_native(obj::Image&, const std::string&, const ir::OrderedEdits&, Target, Report&);
void generate(obj::Image& image, const ir::Program& p, Target target, Report& report,
              device::Mode device_mode) {
    std::set<std::string> candidates, moments;
    for (const auto& fn : p.functions)
        for (const auto& op : fn.code)
            if ((op.target == "hp_chain_sum_i32" || op.target == "hp_dense_checked_sum_i32") &&
                op.args[0].kind == ir::Arg::Kind::null)
                candidates.insert(op.args[2].text);
    for (const auto& k : p.kernels) {
        emit_kernel(image, k, target, report);
        if (candidates.contains(k.symbol) && emit_moments(image, k, target, report))
            moments.insert(k.symbol);
    }
    for (const auto& k : p.byte_maps)
        emit_byte_map(image, k, target, report);
    for (const auto& k : p.recurrences)
        emit_recurrence(image, k, target, report);
    for (const auto& k : p.specializations)
        std::visit([&](const auto& plan) { emit_native(image, k->symbol, plan, target, report); }, k->kernel);
    const unsigned vector_bytes = target.scalar ? 1 : target.avx512f ? 64 : target.avx2 ? 32 : 16;
    report.gpu_targets =
        gpu::emit(image, p.devices, device_mode, vector_bytes, report.details,
                  [&](const std::string& symbol, const gpu::Map& graph) {
                      return p.optimized ? emit_host_map(image, symbol, graph, target, report) : 0u;
                  });
    emit_imports(image, p);
    const Methods methods(image, p, moments, report);
    const ValueMethods values(image, p, target, report);
    bool line_emitted[2]{};
    auto exact_line = [&](const ir::Instruction& op) {
        return p.optimized && target.avx2 && !target.scalar && op.target == "hp_single_round" &&
               (op.args[0].kind == ir::Arg::Kind::null || op.args[0].kind == ir::Arg::Kind::value);
    };
    for (const auto& fn : p.functions) {
        auto available = [&](const auto& op) {
            return (op.target == "hp_chain_sum_i32" || op.target == "hp_dense_checked_sum_i32") &&
                   op.args[0].kind == ir::Arg::Kind::null && moments.contains(op.args[2].text);
        };
        const bool cases = p.optimized && std::ranges::any_of(fn.code, [](const auto& op) {
                               return op.target == "hp_extend";
                           });
        if (!cases && std::ranges::none_of(fn.code, [&](const auto& op) {
                return available(op) || methods.accepts(op) || values.accepts(op) || exact_line(op);
            })) {
            emit_function(image, fn, p.optimized, report);
            continue;
        }
        // The extra pointer belongs to the machine-specific lowering.
        // Supply it before computing the outgoing frame layout.
        auto lowered = fn;
        if (cases)
            values.bind_literal_indices(image, lowered, target, report);
        for (auto& op : lowered.code) {
            methods.bind(op);
            values.bind(op);
            if (exact_line(op)) {
                const bool dot = op.args[0].kind == ir::Arg::Kind::value;
                const auto* label = dot ? "$exact_line_dot" : "$exact_line_sum";
                if (!line_emitted[dot]) {
                    emit_exact_line(image, label, dot, report);
                    line_emitted[dot] = true;
                }
                op.target = "hp_certified_round";
                op.args[2] = ir::Arg::addr(label);
            } else if (available(op)) {
                const bool dense = op.target == "hp_dense_checked_sum_i32";
                op.target = dense ? "hp_dense_bounded_sum_i32" : "hp_chain_sum_moments_i32";
                op.args[dense ? 4 : 5] = ir::Arg::addr(op.args[2].text + "$moments");
            }
        }
        emit_function(image, lowered, p.optimized, report);
    }
}

void requirements(obj::Image& image) {
    auto& text = image[obj::Area::text].bytes;
    while (text.size() % 16)
        text.push_back(0xcc);
    image.define("hapanta_requirements", obj::Area::text, true, true);
    text.insert(text.end(), {0x48, 0x8d, 0x05});
    image.reference(obj::Area::text, "hapanta_local_profile", obj::Fixup::rel32);
    text.push_back(0xc3);
}
} // namespace hap::x64

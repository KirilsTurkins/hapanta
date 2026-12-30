#include "transform/window.hpp"
#include "transform/optimize.hpp"

#include <charconv>

namespace hap::transform {
void windows(ir::Program& program) {
    using namespace ir;
    for (auto& f : program.functions) {
        if (f.specialized)
            continue;
        std::vector<unsigned> widths(f.values + 1);
        for (auto& op : f.code) {
            if (op.target == "hp_number" && op.args[2].text == "ℤ") {
                const auto& text = op.args[1].text;
                auto end = text.data() + text.size();
                unsigned n{};
                auto [p, ec] = std::from_chars(text.data(), end, n);
                if (p == end && ec == std::errc{} && n && n <= 64)
                    widths[op.result] = n;
            }
            if (!op.target.starts_with("hp_window_") || op.target == "hp_window_kernel")
                continue;
            const auto dense = f.dense.find(op.args[1].id());
            if (op.target != "hp_window_add" || dense == f.dense.end() ||
                dense->second.element == Element::i32 || dense->second.shape.size() != 1 ||
                named(dense->second.shape)) {
                program.notes.push_back(f.title + "  sliding " + op.target.substr(10) +
                                        " with checked fallback");
                continue;
            }
            Kernel k;
            k.symbol = "$moving_" + std::to_string(program.kernels.size());
            k.type = dense->second.element;
            k.monad = true;
            if (auto w = widths[op.args[2].id()])
                fixed_window(k, w);
            else {
                k.algorithm = Algorithm::sliding_sum;
                k.nodes.push_back({Op::right});
                k.sites.resize(1);
            }
            op.target = k.width ? "hp_fixed_window_" : "hp_sliding_sum_";
            op.target += k.type == Element::f32 ? "f32" : "f64";
            op.args[0] = k.width ? Arg::imm(k.width) : op.args[2];
            op.args[2] = Arg::addr(k.symbol);
            program.notes.push_back(f.title + "  independent windows in SIMD lanes → " + k.symbol);
            program.kernels.push_back(std::move(k));
        }
    }
}
} // namespace hap::transform

#include "semantics/lower.hpp"

#include <algorithm>
#include <bit>
#include <charconv>
#include <utility>

namespace hap::sem {
namespace {
using namespace ir;

// Only the coefficients used to prove an affine equation are bounded.
// The eventual result (and all computation of it) remains exact.
struct Affine {
    int64_t scale = 0, offset = 0;
    bool valid = false, depends = false;
};

std::optional<Affine> affine(const Function& body, bool lambda) {
    if (body.code.size() > 32 || body.values > 64)
        return {};
    if (!lambda && (!body.integers.contains(3) || !body.integers.at(3).empty()))
        return {};
    std::vector<Affine> values(body.values + 1);
    values[3] = {1, 0, true, true};
    for (const auto& op : body.code) {
        if (op.action == Action::finish && &op == &body.code.back()) {
            const auto v = values[op.args[0].id()];
            // A typed scalar equation lifts a constant over the frame.
            // A lambda receives the entire array, so it must derive its
            // shape from the argument even if the final scale is zero.
            if (v.valid && (!lambda || v.depends))
                return v;
            return {};
        }
        if (op.action != Action::call)
            return {};
        // A lexical name may have been fully inlined before this pass.
        // Leave the field result invalid so actual captures block it.
        if (op.target == "hp_field" && op.args[0].id() == 1)
            continue;
        auto& dst = values[op.result];
        if (op.target == "hp_number" && op.args[2].text == "ℤ") {
            const auto& text = op.args[1].text;
            const auto end = text.data() + text.size();
            auto [p, ec] = std::from_chars(text.data(), end, dst.offset);
            if (p != end || ec != std::errc{})
                return {};
        } else {
            if (op.args[1].kind != Arg::Kind::value)
                return {};
            const auto y = values[op.args[1].id()];
            if (!y.valid)
                return {};
            if (op.target == "hp_neg")
                dst = {-y.scale, -y.offset, true, y.depends};
            else {
                if (op.args[0].kind != Arg::Kind::value)
                    return {};
                const auto x = values[op.args[0].id()];
                if (!x.valid)
                    return {};
                if (op.target == "hp_add")
                    dst = {x.scale + y.scale, x.offset + y.offset};
                else if (op.target == "hp_sub")
                    dst = {x.scale - y.scale, x.offset - y.offset};
                else if (op.target == "hp_mul" && (!x.scale || !y.scale))
                    dst = {x.scale * y.offset + x.offset * y.scale, x.offset * y.offset};
                else
                    return {};
                dst.depends = x.depends || y.depends;
            }
        }
        // At most one term in the product's linear coefficient is
        // nonzero. Its two signed 32-bit factors fit the 64-bit scratch.
        if (!std::in_range<int32_t>(dst.scale) || !std::in_range<int32_t>(dst.offset))
            return {};
        dst.valid = true;
    }
    return {};
}

// Checked arithmetic only allows a single translation per step. A
// second operation could fail between two mutually cancelling updates.
std::optional<int64_t> translation(const Function& body, bool lambda) {
    if (body.code.size() != 3)
        return {};
    if (!lambda) {
        if (!body.dense.contains(3))
            return {};
        const auto& input = body.dense.at(3);
        if (input.element != Element::i32 || !input.shape.empty())
            return {};
    }
    const auto& literal = body.code[0];
    const auto& op = body.code[1];
    const auto& last = body.code[2];
    if (literal.target != "hp_number" || literal.args[2].text != "i32" || last.action != Action::finish ||
        last.args[0].id() != op.result || (op.target != "hp_add" && op.target != "hp_sub"))
        return {};
    const auto delta = std::bit_cast<int64_t>(literal.args[0].bits);
    if (op.args[0].id() == 3 && op.args[1].id() == literal.result)
        return op.target == "hp_add" ? delta : -delta;
    if (op.target == "hp_add" && op.args[0].id() == literal.result && op.args[1].id() == 3)
        return delta;
    return {};
}
} // namespace

Binding Builder::iteration(const Binding& function, const Binding& amount, const Binding& input,
                           const Span& at) {
    using namespace ir;
    const bool lambda = bool(function.lambda);
    if (!lambda && (!function.equation || function.equation->left || function.contract || function.effect))
        return {};
    auto typed = [&](Binding result) {
        result.type = input.type;
        result.shape = input.shape;
        return result;
    };
    if ((lambda || !function.map.empty()) && (input.type == "f32" || input.type == "f64")) {
        // Only a statically resolved, total scalar equation permits
        // exchanging the order of the cell and iteration loops.
        Kernel k;
        if (lambda) {
            auto step = transform::pointwise_lambda(function.lambda, input.type);
            if (!step)
                return {};
            k = std::move(*step);
        } else {
            const auto& kernels = c.program.kernels;
            const auto step = std::find_if(kernels.begin(), kernels.end(),
                                           [&](const Kernel& graph) { return graph.symbol == function.map; });
            const auto type = input.type == "f32" ? Element::f32 : Element::f64;
            if (step == kernels.end() || step->type != type || !step->monad ||
                step->algorithm != Algorithm::map || step->needs_fma() || step->needs_avx2())
                return {};
            k = *step;
        }
        k.algorithm = Algorithm::iterate;
        if (!c.options.kernels.accepts(k))
            return {};
        k.symbol = c.fresh("iterate");
        auto out = call("dense_iterate_" + input.type, at, amount.arg(), input.arg(), Arg::addr(k.symbol));
        c.program.kernels.push_back(std::move(k));
        c.program.notes.push_back(fn.title + "  ⍣ repeated scalar map in registers");
        return typed(out);
    }
    if (function.body_index == unknown)
        return {};
    const auto& body = c.program.functions.at(function.body_index);
    if (input.type == "ℤ") {
        auto step = affine(body, lambda);
        if (!step)
            return {};
        c.program.notes.push_back(fn.title + "  ⍣ exact affine composition");
        const auto bias = Arg::imm(static_cast<uint64_t>(step->offset));
        if (step->scale == 1 && step->offset) {
            // Expose the resulting translation to range and run fusion.
            auto shift = call("advance_delta", at, amount.arg(), bias);
            fn.integers.emplace(shift.id, Shape{});
            return typed(call("add", at, shift.arg(), input.arg()));
        }
        auto out = call("advance_integer", at, amount.arg(), input.arg(),
                        Arg::imm(static_cast<uint64_t>(step->scale)));
        fn.code.back().args[4] = bias;
        return typed(out);
    }
    if (input.type != "i32")
        return {};
    auto delta = translation(body, lambda);
    if (!delta)
        return {};
    Kernel k;
    k.symbol = c.fresh("advance");
    k.type = Element::i32;
    k.broadcast = true;
    k.nodes = {{Op::left}, {Op::right}, {Op::add, 0, 1}};
    k.result = 2;
    k.sites.resize(3);
    if (!c.options.kernels.accepts(k))
        return {};
    auto out = call("advance_i32", at, amount.arg(), input.arg(), Arg::addr(k.symbol));
    fn.code.back().args[4] = Arg::imm(static_cast<uint64_t>(*delta));
    fn.code.back().args[5] = body.code[1].args[3];
    c.program.kernels.push_back(std::move(k));
    c.program.notes.push_back(fn.title + "  ⍣ checked translation in step order");
    return typed(out);
}
} // namespace hap::sem

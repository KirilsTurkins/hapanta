#include "semantics/lower.hpp"
#include "gpu/compose.hpp"
#include "common/literal.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <functional>

namespace hap::sem {
namespace {
using gpu::Lane;
using gpu::Op;
using gpu::Step;
using gpu::Map;
using gpu::Value;
using Lookup = std::function<const Map*(const E&, Lane, size_t)>;

bool glyph(const E& x, std::string_view text) {
    return x && x->kind == Syntax::primitive && x->text == text;
}
bool literal(const E& x) {
    return x && (x->kind == Syntax::number || x->kind == Syntax::strand);
}
std::optional<uint32_t> channels(const E& x, bool indices) {
    if (!x || x->kind != Syntax::strand || x->args.size() != 4)
        return {};
    uint32_t word = 0;
    for (unsigned i = 0; i < 4; ++i) {
        const auto& item = x->args[i];
        if (item->kind != Syntax::number)
            return {};
        if (indices) {
            if (item->text.size() != 1 || item->text[0] < '0' || item->text[0] > '3')
                return {};
            word |= static_cast<uint32_t>(item->text[0] - '0') << (4 * i);
        } else {
            const auto v = number(item->text);
            if (v.form != "u8")
                return {};
            word |= static_cast<uint32_t>(v.bits) << (8 * i);
        }
    }
    return word;
}

// A candidate is a pure, closed lane expression. The graph verifier
// checks storage, use-def chains and representability before emission.
struct Proof {
    Map map;
    std::array<E, device::max_inputs> inputs{};
    std::array<std::string_view, 2> names{};
    std::vector<std::pair<std::string_view, Value>> locals;
    const Lookup& lookup;
    size_t visited = 0, named = 0;
    bool primitive = false, unary = true;
    using Result = std::optional<Value>;

    Proof(Lane lane, const Lookup& resolve) : map{lane, {}}, lookup(resolve) {}
    bool opaque_pixels() const {
        return map.lane == Lane::rgba && names[0].empty();
    }
    Result read(const E& x) {
        if (x->verb || builtin_form(x->text) || x->text == "true" || x->text == "false" || x->text == "_")
            return {};
        for (auto [name, id] : locals)
            if (name == x->text)
                return id;
        if (names[0].empty()) {
            // Inline regions discover inputs in right-to-left evaluation
            // order. Equations already know which side owns each input.
            for (Value i = 0; i != device::max_inputs; ++i) {
                if (!inputs[i])
                    inputs[i] = x;
                if (inputs[i]->text == x->text)
                    return i;
            }
        } else {
            for (Value i = 0; i != 2; ++i)
                if (names[i] == x->text) {
                    inputs[i] = x;
                    return i;
                }
        }
        return {};
    }
    Result emit(Step step) {
        primitive = true;
        return gpu::append(map, step);
    }
    std::optional<uint32_t> immediate(const E& item) const {
        if (map.lane == Lane::rgba)
            return channels(item, false);
        if (item->kind != Syntax::number)
            return {};
        const auto n = number(item->text);
        if (n.form != gpu::kind(map.lane))
            return {};
        if (map.lane == Lane::integer) {
            int32_t value{};
            const auto* end = n.exact.data() + n.exact.size();
            const auto [last, ec] = std::from_chars(n.exact.data(), end, value);
            if (ec != std::errc{} || last != end)
                return {};
            return static_cast<uint32_t>(value);
        }
        return static_cast<uint32_t>(n.bits);
    }
    Result visit(const E& x, size_t depth = 0) {
        if (!x || depth > gpu::max_steps || ++visited > 4 * gpu::max_steps)
            return {};
        if (x->kind == Syntax::name)
            return read(x);
        if (x->kind == Syntax::bracket && map.lane == Lane::rgba && !opaque_pixels() && x->args.size() == 2 &&
            x->labels.size() == 1 && x->labels.front().empty()) {
            const auto selector = channels(x->args[1], true);
            auto value = visit(x->args[0], depth + 1);
            if (value && selector)
                return emit({Op::permute, *value, gpu::constant, *selector});
            return {};
        }
        if (x->kind != Syntax::call)
            return {};
        const auto& v = x->args[0];
        const auto& a = x->args[1];
        const auto& b = x->args[2];
        if (v->kind != Syntax::primitive && v->kind != Syntax::modifier) {
            const size_t arity = a ? 2 : 1;
            const auto* callee = lookup(v, map.lane, arity);
            if (!callee)
                return {};
            std::array<Value, 2> args{};
            auto rhs = visit(b, depth + 1);
            if (!rhs)
                return {};
            args[gpu::right_input] = *rhs;
            if (a) {
                auto lhs = visit(a, depth + 1);
                if (!lhs)
                    return {};
                args[gpu::left_input] = *lhs;
                unary = false;
            }
            ++named;
            return gpu::compose(map, *callee, std::span(args).first(arity));
        }
        // An arbitrary inline array cannot be indexed as if it were
        // a pixel cell. Only a declared u8[4] equation can do that.
        if (opaque_pixels())
            return {};
        const bool bit = v->kind == Syntax::modifier && v->text == "∵" && v->args.size() == 1;
        if (!a) {
            if (gpu::signed_lane(map.lane) && (glyph(v, "∣") || glyph(v, "-"))) {
                if (auto right = visit(b, depth + 1))
                    return emit({glyph(v, "∣") ? Op::absolute : Op::reverse_subtract, *right});
                return {};
            }
            if (bit && glyph(v->args[0], "¬") && map.lane != Lane::real)
                if (auto right = visit(b, depth + 1))
                    return emit(
                        {Op::bit_xor, *right, gpu::constant, map.lane == Lane::byte ? 255u : UINT32_MAX});
            return {};
        }
        const bool real = map.lane == Lane::real;
        Op op{};
        if (bit && !real) {
            const auto& g = v->args.front();
            if (glyph(g, "⊻"))
                op = Op::bit_xor;
            else if (glyph(g, "∧"))
                op = Op::bit_and;
            else if (glyph(g, "∨"))
                op = Op::bit_or;
            else
                return {};
        } else if (glyph(v, "+"))
            op = real ? Op::fadd : Op::add;
        else if (glyph(v, "×"))
            op = real ? Op::fmul : Op::multiply;
        else if (glyph(v, "-"))
            op = real ? Op::freverse_subtract : Op::reverse_subtract;
        else if (!real && glyph(v, "⌊"))
            op = Op::minimum;
        else if (!real && glyph(v, "⌈"))
            op = Op::maximum;
        else
            return {};
        const bool left = literal(a);
        if (left || literal(b)) {
            auto bits = immediate(left ? a : b);
            auto arg = visit(left ? b : a, depth + 1);
            if (!bits || !arg)
                return {};
            if (!left && op == Op::reverse_subtract) {
                if (!gpu::signed_lane(map.lane) || *bits == (1u << 31))
                    return {};
                op = Op::add;
                *bits = 0u - *bits;
            }
            if (!left && op == Op::freverse_subtract) {
                op = Op::fadd;
                *bits ^= 0x80000000u;
            }
            return emit({op, *arg, gpu::constant, *bits});
        }
        auto right = visit(b, depth + 1);
        auto lhs = visit(a, depth + 1);
        if (!right || !lhs)
            return {};
        return emit({op, *right, *lhs});
    }
};

struct Parameter {
    std::string_view name, type;
    bool pixel = false;
};
std::optional<Parameter> parameter(E input) {
    Parameter p;
    if (calls(input, "∷")) {
        auto form = input->args[2];
        if (form->kind == Syntax::bracket) {
            const auto& axis = form->args[1];
            p.pixel = form->args.size() == 2 && form->labels.front().empty() &&
                      axis->kind == Syntax::number && axis->text == "4";
            form = form->args[0];
        }
        if (form->kind != Syntax::name || !builtin_form(form->text))
            return {};
        p.type = form->text;
        input = input->args[1];
    }
    if (!input || input->kind != Syntax::name)
        return {};
    p.name = input->text;
    return p;
}

struct Plan {
    std::array<E, device::max_inputs> inputs{};
    std::vector<Map> variants;
    size_t named = 0;
    bool unary = false;
    void explain(std::vector<std::string>& notes) const {
        if (named)
            notes.push_back("GPU  fused " + std::to_string(named) +
                            (unary        ? " unary calls into one map"
                             : named == 1 ? " marked call into one map"
                                          : " marked calls into one map"));
    }
};

// A straight-line block can use a previous immutable definition. Every
// evaluated step must reach the result. A guard, an effect or a computed
// binding keeps the entire block on the ordinary host path.
bool recognize(Proof& p, const E& result, std::span<const Stmt> bindings) {
    for (const auto& stmt : bindings) {
        if (stmt.kind != Statement::definition || stmt.effect || stmt.name.empty() || stmt.name == "_" ||
            stmt.shared || stmt.name == p.names[0] || stmt.name == p.names[1])
            return false;
        for (auto [name, id] : p.locals)
            if (name == stmt.name)
                return false;
        auto id = p.visit(stmt.value);
        if (!id)
            return false;
        p.locals.emplace_back(stmt.name, *id);
    }
    const auto id = p.visit(result);
    return id && *id + size_t{1} == gpu::first_result + p.map.steps.size();
}

std::optional<Plan> prove(const E& body, const Lookup& lookup, Parameter b = {}, Parameter a = {},
                          std::span<const Stmt> bindings = {}) {
    if (!body || bindings.size() > gpu::max_steps ||
        (!a.name.empty() && (a.name == b.name || a.type != b.type)))
        return {};
    Plan plan;
    try {
        for (auto lane : {Lane::rgba, Lane::byte, Lane::word, Lane::i32, Lane::integer, Lane::real}) {
            if (lane == Lane::rgba && !b.name.empty() && (!b.pixel || (!a.name.empty() && !a.pixel)))
                continue;
            if (!b.type.empty() && b.type != gpu::kind(lane))
                continue;
            Proof p(lane, lookup);
            p.names = {b.name, a.name};
            if (!recognize(p, body, bindings) || !p.inputs[0] || (!a.name.empty() && !p.inputs[1]))
                continue;
            // A single call with no other work already has a dispatcher.
            if (p.named == 1 && !p.primitive)
                continue;
            p.map.arity = 1;
            while (p.map.arity < p.inputs.size() && p.inputs[p.map.arity])
                ++p.map.arity;
            if (!gpu::valid(p.map))
                continue;
            if (!plan.variants.empty() && plan.inputs != p.inputs)
                continue;
            plan.named = p.named;
            plan.unary = p.unary && !p.primitive;
            plan.inputs = p.inputs;
            plan.variants.push_back(std::move(p.map));
            if (!b.type.empty() || lane == Lane::rgba)
                break;
        }
    } catch (const std::invalid_argument&) {
        // Ordinary semantic analysis owns literal range diagnostics.
        return {};
    }
    if (plan.variants.empty())
        return {};
    return plan;
}

std::optional<Plan> equation_map(const Stmt& s, const Lookup& lookup) {
    if (s.effect || !s.right)
        return {};
    auto b = parameter(s.right);
    auto a = s.left ? parameter(s.left) : std::optional{Parameter{}};
    if (!a || !b)
        return {};
    if (s.value)
        return prove(s.value, lookup, *b, *a);
    if (s.body.empty() || s.body.back().kind != Statement::result)
        return {};
    return prove(s.body.back().value, lookup, *b, *a, std::span(s.body).first(s.body.size() - 1));
}
} // namespace

bool Builder::local_device() const {
    return !c.options.debug && !c.options.recording && c.options.mode != Mode::check;
}

void Builder::place(Binding& function, const Stmt& equation, const Span& at, const Stmt* result_law) {
    if (!local_device())
        return;
    if (auto map = equation_map(equation, [&](const E& v, Lane lane, size_t arity) {
            return device_callee(v, lane, arity, &equation);
        })) {
        map->explain(c.program.notes);
        attach_device(function, map->variants, at, result_law);
    } else
        c.program.notes.push_back(equation.name + "  GPU preference: CPU fallback (no proven map)");
}

// Outline the exact expression as a CPU rule. Input reads occur once
// in the enclosing frame, before choosing a device implementation.
Binding Builder::region(const E& x) {
    auto p =
        prove(x, [&](const E& v, Lane lane, size_t arity) { return device_callee(v, lane, arity, nullptr); });
    if (!p)
        return {};
    p->explain(c.program.notes);
    Binding right, left;
    Builder child(*this, "GPU region", x->at);
    auto bind_input = [&](const E& name, const Binding& source, Id slot) {
        Binding input(slot, source.type, source.form);
        input.shape = source.shape;
        child.device_inputs.emplace_back(name->text, std::move(input));
    };
    const auto arity = p->variants.front().arity;
    if (arity <= 2) {
        right = value(p->inputs[0]);
        left = value(p->inputs[1]);
        bind_input(p->inputs[0], right, 3);
        if (left)
            bind_input(p->inputs[1], left, 2);
    } else {
        for (size_t i = 0; i < arity; ++i) {
            const auto& input = p->inputs[i];
            const auto* key = device::input_keys[i];
            auto source = value(input);
            right = with(right, key, source, input->at);
            auto element = child.call("field", input->at, Arg::value(3), {}, Arg::str(key));
            bind_input(input, source, element.id);
        }
    }
    auto result = child.expression_value(x);
    child.finish(result);
    const auto symbol = child.fn.symbol;
    auto env = publish(child, x->at);
    auto any = call("any", x->at);
    auto host = call(left ? "rule_pp" : "rule_p", x->at, Arg::addr(symbol), env.arg(), any.arg());
    if (left)
        fn.code.back().args[4] = any.arg();
    attach_device(host, p->variants, x->at);
    result.id = call("call", x->at, host.arg(), left.arg(), right.arg()).id;
    return result;
}
} // namespace hap::sem

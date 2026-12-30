#include "transform/kernel.hpp"
#include "transform/rounded.hpp"
#include "common/literal.hpp"
#include "common/map_guard.hpp"
#include "transform/window.hpp"
#include "transform/selection.hpp"

#include <algorithm>
#include <bit>
#include <charconv>
#include <set>
#include <tuple>

namespace hap::transform {
namespace {
using ir::Op;
using ir::Term;
using floating::Unsupported;
struct Input {
    std::string name;
    std::string type;
    size_t rank = 0;
    std::string axis;
};
Input parameter(const E& p) {
    if (!p)
        return {};
    if (p->kind != Syntax::call || p->args[0]->text != "∷" || !p->args[1] || p->args[1]->kind != Syntax::name)
        throw Unsupported{};
    auto type = p->args[2];
    Input input;
    input.name = p->args[1]->text;
    if (type->kind == Syntax::bracket) {
        input.rank = type->labels.size();
        if (input.rank == 1) {
            input.axis = type->labels[0];
            if (input.axis.empty() && type->args[1]->kind == Syntax::name)
                input.axis = type->args[1]->text;
        }
        type = type->args[0];
    }
    if (type->kind != Syntax::name)
        throw Unsupported{};
    input.type = type->text;
    return input;
}
using floating::Scope;
struct Graph {
    const Definitions& visible;
    const Resolutions* bindings;
    bool optimize;
    ir::Kernel kernel;
    std::string form;
    std::set<const Stmt*> visiting;
    using Key = std::tuple<Op, unsigned, unsigned, uint64_t, unsigned>;
    std::map<Key, unsigned> cache;

    const Stmt* resolve(const E& call, bool record = false) const {
        // Follow lexical bindings across library boundaries. Re-resolving
        // a private helper in the caller could silently select a namesake.
        if (bindings) {
            auto pos = bindings->find(call.get());
            return pos == bindings->end() ? nullptr : pos->second;
        }
        if (call->kind == Syntax::field && !record)
            return nullptr;
        auto pos = visible.find(qualified_name(call));
        return pos == visible.end() ? nullptr : pos->second;
    }

    unsigned push(Term t, const std::string& site = {}) {
        const auto key = Key{t.op, t.a, t.b, t.bits, t.c};
        if (optimize) {
            if (const auto it = cache.find(key); it != cache.end()) {
                ++kernel.eliminated;
                return it->second;
            }
        }
        const auto id = static_cast<unsigned>(kernel.nodes.size());
        if (id >= 4096)
            throw Unsupported{};
        cache.emplace(key, id);
        kernel.nodes.push_back(t);
        kernel.sites.push_back(site);
        return id;
    }

    unsigned expression(const E& x, const Scope& scope) {
        if (x->kind == Syntax::number) {
            Number n;
            try {
                n = number(x->text);
            } catch (const std::invalid_argument& e) {
                fail(x->at, e.what());
            }
            if (n.form != form)
                throw Unsupported{};
            return push({Op::literal, 0, 0, n.bits});
        }
        if (x->kind == Syntax::name) {
            auto it = scope.find(x->text);
            if (it == scope.end() || it->second.possible)
                throw Unsupported{};
            return it->second.id;
        }
        if (x->kind != Syntax::call)
            throw Unsupported{};
        if (!visiting.empty() && form != "i32" && floating::decode(x, form)) {
            kernel.encoding = true;
            return floating::Words<Graph>{*this, scope}.word(x->args[2]->args[2]).id;
        }
        // In a typed scalar body both strands are built per cell. In an
        // array expression they might instead attempt to stack vectors.
        if (!visiting.empty() && form != "i32" &&
            (floating::call(x, "∑", true) || (!x->args[1] && x->args[2]->kind == Syntax::record))) {
            auto terms = x->args[1]
                             ? floating::multiply_add(x, form)
                             : floating::RecordFormula(x->args[2], form).prove(resolve(x->args[0], true));
            Term t{Op::fma};
            t.a = expression(terms[0], scope);
            t.b = expression(terms[1], scope);
            t.c = expression(terms[2], scope);
            return push(t, fault_site(x));
        }
        const auto right = expression(x->args[2], scope);
        const auto left = x->args[1] ? std::optional{expression(x->args[1], scope)} : std::nullopt;
        return apply(x->args[0], left, right, fault_site(x));
    }

    unsigned apply(const E& v, std::optional<unsigned> a, unsigned b, const std::string& site) {
        const auto& op = v->text;
        if (v->kind == Syntax::modifier && op == "∵" && form == "i32" &&
            v->args[0]->kind == Syntax::primitive) {
            const auto& g = v->args[0]->text;
            if (!a && g == "¬")
                return push({Op::bit_not, b}, site);
            if (a && g == "∧")
                return push({Op::bit_and, *a, b}, site);
            if (a && g == "∨")
                return push({Op::bit_or, *a, b}, site);
            if (a && g == "⊻")
                return push({Op::bit_xor, *a, b}, site);
            throw Unsupported{};
        }
        if (v->kind == Syntax::modifier && op == "⍨")
            return apply(v->args[0], b, a.value_or(b), site);
        if (v->kind == Syntax::name || v->kind == Syntax::field) {
            if (auto method = resolve(v))
                return body(*method, a, b);
        }
        if (v->kind != Syntax::primitive)
            throw Unsupported{};
        if (!a) {
            if (op == "+")
                return b;
            if (op == "-")
                return push({Op::neg, b}, site);
            if (op == "⌊" && form != "i32")
                return push({Op::floor_float, b}, site);
            if (op == "⌈" && form != "i32")
                return push({Op::ceil_float, b}, site);
            if (op == "√" && form != "i32")
                return push({Op::root, b}, site);
            if (op == "∣")
                return push({Op::abs, b}, site);
            if (op == "×" && form == "i32")
                return push({Op::sign, b}, site);
            if (op == "÷" && form != "i32") {
                uint64_t bits = form == "f32" ? std::bit_cast<uint32_t>(1.0f) : std::bit_cast<uint64_t>(1.0);
                return push({Op::div, push({Op::literal, 0, 0, bits}), b}, site);
            }
            throw Unsupported{};
        }
        if (op == "+")
            return push({Op::add, *a, b}, site);
        if (op == "-")
            return push({Op::sub, *a, b}, site);
        if (op == "×")
            return push({Op::mul, *a, b}, site);
        if (op == "÷" && form != "i32")
            return push({Op::div, *a, b}, site);
        if (op == "⌊")
            return push({Op::minimum, *a, b}, site);
        if (op == "⌈")
            return push({Op::maximum, *a, b}, site);
        throw Unsupported{};
    }

    void require_array_result() const {
        // A scalar expression does not automatically produce a copy per
        // array element. Only dense inputs contribute an iteration space.
        std::vector<bool> array_value;
        for (const auto& t : kernel.nodes) {
            bool ranked = (t.op == Op::left && !kernel.broadcast) || t.op == Op::right;
            if (t.op > Op::literal)
                ranked = array_value.at(t.a) || (arity(t.op) >= 2 && array_value.at(t.b)) ||
                         (arity(t.op) == 3 && array_value.at(t.c));
            array_value.push_back(ranked);
        }
        if (!array_value[kernel.result])
            throw Unsupported{};
    }

    // Recognize a producer-consumer region by its operators, argument
    // positions and cell ranks. Names are immaterial.
    void array(const Stmt& s, const Input& l, const Input& r) {
        if (kernel.visible && s.value && s.value->kind == Syntax::call && s.left && !l.rank &&
            l.type == "ℤ" && r.rank == 1 && l.name != r.name && form != "i32") {
            // The left scalar controls the traversal. Only the right
            // array participates in the floating expression itself.
            const auto& call = s.value->args;
            const auto& v = call.front();
            if (call[1] || v->kind != Syntax::modifier || v->text != "⍣" || v->args.size() != 2 ||
                v->args[1]->kind != Syntax::name || v->args[1]->text != l.name ||
                call[2]->kind != Syntax::name || call[2]->text != r.name)
                throw Unsupported{};
            const auto& step = v->args[0];
            const auto state = push({Op::right});
            kernel.algorithm = ir::Algorithm::iterate;
            kernel.monad = true;
            if (step->kind == Syntax::lambda) {
                kernel.result = expression(step->args.front(), Scope{{"⍵", state}});
                require_array_result();
            } else if (step->kind == Syntax::name) {
                const auto* declaration = resolve(step);
                if (!declaration)
                    throw Unsupported{};
                kernel.result = body(*declaration, std::nullopt, state);
            } else
                throw Unsupported{};
            if (kernel.needs_fma() || kernel.needs_avx2() || kernel.guarded())
                throw Unsupported{};
            return;
        }
        // In applications the SSA pass recognizes the same pattern in
        // arbitrary binding chains. Raw exports take threshold, vector,
        // output and length, returning only the number of selected items.
        const bool count = s.value && s.value->kind == Syntax::call && !s.value->args[1] &&
                           s.value->args[0]->kind == Syntax::primitive && s.value->args[0]->text == "≢";
        const auto& selection = count ? s.value->args[2] : s.value;
        if (kernel.visible && selection && selection->kind == Syntax::bracket && s.left && !l.rank &&
            r.rank == 1 && l.type == r.type && l.name != r.name && selection->labels.size() == 1 &&
            selection->labels.front().empty()) {
            auto named = [](const E& e, const Input& input) {
                return e && e->kind == Syntax::name && e->text == input.name;
            };
            const auto& mask = selection->args[1];
            if (!named(selection->args[0], r) || mask->kind != Syntax::call ||
                mask->args[0]->kind != Syntax::primitive)
                throw Unsupported{};
            const bool reverse = named(mask->args[1], l);
            if (!named(mask->args[1], reverse ? l : r) || !named(mask->args[2], reverse ? r : l))
                throw Unsupported{};
            auto cmp = predicate(mask->args[0]->text, reverse);
            if (!cmp)
                throw Unsupported{};
            kernel.algorithm = count ? ir::Algorithm::count : ir::Algorithm::filter;
            kernel.predicate = *cmp;
            return;
        }
        if (kernel.visible && s.value && s.value->kind == Syntax::call && !s.left && r.rank == 1 &&
            form == "i32" && !s.value->args[1] && s.value->args[2]->kind == Syntax::name &&
            s.value->args[2]->text == r.name) {
            const auto& verb = s.value->args[0];
            if (verb->kind != Syntax::modifier || !verb->labels.empty() ||
                (verb->text != "/" && verb->text != "\\") || verb->args[0]->text != "+")
                throw Unsupported{};
            kernel.algorithm = verb->text == "/" ? ir::Algorithm::checked_sum : ir::Algorithm::checked_scan;
            return;
        }
        const auto extreme = [](const E& v) {
            return v->kind == Syntax::modifier && v->text == "/" && v->args[0]->kind == Syntax::primitive &&
                   (v->args[0]->text == "⌊" || v->args[0]->text == "⌈");
        };
        if (kernel.visible && s.value && s.left && !l.rank && r.rank == 1 && l.type == r.type &&
            l.name != r.name && form != "i32") {
            kernel.broadcast = true;
            auto expr = s.value;
            if (expr->kind == Syntax::call && !expr->args[1]) {
                const auto& verb = expr->args[0];
                if (verb->kind == Syntax::modifier && verb->labels.empty() &&
                    (verb->text == "/" || verb->text == "/₂") && verb->args[0]->text == "+") {
                    kernel.algorithm = verb->text == "/" ? ir::Algorithm::sum : ir::Algorithm::tree;
                    expr = expr->args[2];
                } else if (extreme(verb) && verb->labels.empty()) {
                    kernel.algorithm =
                        verb->args[0]->text == "⌊" ? ir::Algorithm::minimum : ir::Algorithm::maximum;
                    expr = expr->args[2];
                }
            }
            Scope scope;
            scope[l.name] = push({Op::left});
            scope[r.name] = push({Op::right});
            kernel.result = expression(expr, scope);
            require_array_result();
            return;
        }
        if (!s.value || s.value->kind != Syntax::call || form == "i32" ||
            (s.left && (l.type != r.type || l.rank != r.rank)))
            throw Unsupported{};
        const auto& call = s.value->args;
        const auto& v = call.front();
        if (v->kind != Syntax::modifier)
            throw Unsupported{};
        if (v->text == "." && v->args[0]->text == "+" && v->args[1]->text == "×" && s.left && call[1] &&
            call[1]->kind == Syntax::name && call[1]->text == l.name && call[2]->kind == Syntax::name &&
            call[2]->text == r.name) {
            if (r.rank == 2) {
                kernel.algorithm = ir::Algorithm::matrix;
                return;
            }
            if (r.rank != 1 || l.axis != r.axis)
                throw Unsupported{};
            kernel.algorithm = ir::Algorithm::dot;
            const auto left = push({Op::left}), right = push({Op::right});
            kernel.result = push({Op::mul, left, right});
            return;
        }
        // Raw axis kernels reduce or scan rows of one dense matrix.
        // Applications retain the axis label in their SSA call, so the
        // region pass can handle any rank and preserve outer dimensions.
        const bool rows = kernel.visible && r.rank == 2 && v->args[0]->kind == Syntax::primitive &&
                          v->args[0]->text == "+" && (v->text == "/" || v->text == "\\") && v->labels.empty();
        if (kernel.visible && r.rank == 2 && !call[1] && v->args[0]->kind == Syntax::primitive &&
            v->args[0]->text == "+" && v->text == "/" && v->labels == std::vector<std::string>{"1"}) {
            kernel.algorithm = ir::Algorithm::row_sum;
            Scope scope;
            if (s.left)
                scope[l.name] = push({Op::left});
            scope[r.name] = push({Op::right});
            kernel.result = expression(call[2], scope);
            if (!kernel.row_expression())
                throw Unsupported{};
            return;
        }
        if ((!rows && r.rank != 1) || call[1] || (s.left && l.axis != r.axis))
            throw Unsupported{};
        const auto sum = [](const E& op) {
            return op->kind == Syntax::modifier && op->text == "/" && op->args[0]->text == "+";
        };
        const bool pairwise =
            v->text == "/₂" && v->args[0]->kind == Syntax::primitive && v->args[0]->text == "+";
        E width;
        if (sum(v) && v->labels == std::vector<std::string>{"1"} && !s.left && r.axis.empty() &&
            call[2]->kind == Syntax::call) {
            const auto& producer = call[2]->args;
            auto p = resolve(producer[0]);
            if (!p || !window_producer(*p) || !producer[1] || producer[2]->kind != Syntax::name ||
                producer[2]->text != r.name)
                throw Unsupported{};
            width = producer[1];
        } else if (sum(v) || pairwise || rows || (kernel.visible && extreme(v))) {
            if (!v->labels.empty() && v->labels[0] != (r.axis.empty() ? "0" : r.axis))
                throw Unsupported{};
            kernel.algorithm =
                rows         ? (v->text == "/" ? ir::Algorithm::axis_sum : ir::Algorithm::axis_scan)
                : pairwise   ? ir::Algorithm::tree
                : extreme(v) ? (v->args[0]->text == "⌊" ? ir::Algorithm::minimum : ir::Algorithm::maximum)
                             : ir::Algorithm::sum;
            Scope scope;
            if (s.left)
                scope[l.name] = push({Op::left});
            scope[r.name] = push({Op::right});
            kernel.result = expression(call[2], scope);
            require_array_result();
            return;
        }
        if (!width) {
            if (v->text != "⌺" || s.left || !r.axis.empty() || !sum(v->args[0]) ||
                !v->args[0]->labels.empty() || call[2]->kind != Syntax::name || call[2]->text != r.name)
                throw Unsupported{};
            width = v->args[1];
        }
        if (width->kind != Syntax::number)
            throw Unsupported{};
        const auto& text = width->text;
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), kernel.width);
        if (end != text.data() + text.size() || error != std::errc{} || !kernel.width || kernel.width > 64)
            throw Unsupported{};
        fixed_window(kernel, kernel.width);
    }

    // Only expressions in the non-trapping floating sublanguage may be
    // evaluated on an unselected lane. A mask is always all ones or zero,
    // so selection preserves payloads, signed zero and infinities.
    unsigned condition(const E& test, const Scope& scope) {
        if (form == "i32" || test->kind != Syntax::call || test->args[0]->kind != Syntax::primitive)
            throw Unsupported{};
        const auto& op = test->args[0]->text;
        const auto& x = test->args[1];
        const auto& y = test->args[2];
        if (!x) {
            if (op != "¬")
                throw Unsupported{};
            auto ones = push({Op::literal, 0, 0, form == "f32" ? UINT32_MAX : UINT64_MAX});
            return push({Op::mask_andnot, condition(y, scope), ones});
        }
        if (op == "∧" || op == "∨")
            return push(
                {op == "∧" ? Op::mask_and : Op::merge_bits, condition(x, scope), condition(y, scope)});
        const auto a = expression(x, scope), b = expression(y, scope);
        if (op == "=" || op == "≠")
            return push({op == "=" ? Op::mask_eq : Op::mask_ne, a, b});
        if (op == "<" || op == "≤")
            return push({op == "<" ? Op::mask_lt : Op::mask_le, a, b});
        if (op == ">" || op == "≥")
            return push({op == ">" ? Op::mask_lt : Op::mask_le, b, a});
        throw Unsupported{};
    }

    unsigned body(const Stmt& s, std::optional<unsigned> x, unsigned y) {
        if (s.effect || s.kind != Statement::equation || bool(s.left) != x.has_value() ||
            visiting.size() >= 32 || !visiting.insert(&s).second)
            throw Unsupported{};
        auto l = parameter(s.left), r = parameter(s.right);
        if (l.rank || r.rank || r.type != form || (x && l.type != form))
            throw Unsupported{};
        Scope scope{{r.name, y}};
        if (x && !scope.emplace(l.name, *x).second)
            fail(s.at, "duplicate parameter " + l.name);
        std::vector<std::pair<unsigned, unsigned>> exits;
        std::optional<unsigned> result;
        if (s.value)
            result = expression(s.value, scope);
        for (auto& step : s.body) {
            if (step.kind == Statement::definition && !step.value->verb && !result) {
                floating::Words<Graph> words{*this, scope};
                const auto encoded = form != "i32" && words.recognizes(step.value);
                kernel.encoding |= encoded;
                auto id = encoded ? words.word(step.value) : floating::Cell{expression(step.value, scope)};
                if (!scope.emplace(step.name, id).second)
                    fail(step.at, "duplicate name " + step.name);
            } else if (step.kind == Statement::guard && !result) {
                auto predicate = condition(step.left, scope);
                // The original equation is still available for cells outside
                // the vector domain. Only the outermost leading guard can
                // install a marker, so no expression consumes the marker.
                if (kernel.replay_first && visiting.size() == 1 && &step == &s.body.front()) {
                    auto bits = form == "f32" ? guard::single : guard::wide;
                    exits.emplace_back(predicate, push({Op::literal, 0, 0, bits}));
                } else
                    exits.emplace_back(predicate, expression(step.value, scope));
            } else if (step.kind == Statement::result && &step == &s.body.back())
                result = expression(step.value, scope);
            else
                throw Unsupported{};
        }
        if (!result)
            throw Unsupported{};
        for (auto it = exits.rbegin(); it != exits.rend(); ++it) {
            auto [test, value] = *it;
            auto hit = push({Op::mask_and, test, value});
            auto miss = push({Op::mask_andnot, test, *result});
            *result = push({Op::merge_bits, hit, miss});
        }
        visiting.erase(&s);
        return *result;
    }
};
} // namespace

std::optional<ir::Kernel> pointwise_lambda(const E& body, const std::string& type) {
    if (type != "f32" && type != "f64")
        return {};
    try {
        const Definitions empty;
        // The anonymous verb takes its entire argument. Accept only
        // scalar primitives over it and literals of this element type.
        Graph g{empty, nullptr, true, {}, type, {}, {}};
        g.kernel.monad = true;
        g.kernel.type = type == "f32" ? ir::Element::f32 : ir::Element::f64;
        const Scope input{{"⍵", g.push({Op::right})}};
        g.kernel.result = g.expression(body, input);
        if (g.kernel.nodes.size() > 32 || g.kernel.needs_fma() || g.kernel.needs_avx2())
            return {};
        g.require_array_result();
        return std::move(g.kernel);
    } catch (const Unsupported&) {
        return {};
    }
}

std::optional<ir::Kernel> specialize(const Stmt& s, const Definitions& visible, std::string symbol,
                                     bool external, bool optimize, const Resolutions* bindings,
                                     std::string_view recovery_law) {
    try {
        if (s.kind != Statement::equation || s.effect)
            return {};
        auto r = parameter(s.right);
        Graph g{visible, bindings, optimize, {}, r.type, {}, {}};
        if (r.type == "f32")
            g.kernel.type = ir::Element::f32;
        else if (r.type == "f64")
            g.kernel.type = ir::Element::f64;
        else if (r.type == "i32")
            g.kernel.type = ir::Element::i32;
        else
            return {};
        if (!recovery_law.empty()) {
            if (external || r.rank || r.type != recovery_law || r.type == "i32" || s.body.size() < 2 ||
                s.body.front().kind != Statement::guard)
                return {};
            g.kernel.replay_first = true;
        }
        g.kernel.monad = !s.left;
        g.kernel.symbol = std::move(symbol);
        g.kernel.visible = external;
        if (r.rank) {
            g.array(s, parameter(s.left), r);
            if (!external && g.kernel.guarded())
                return {};
            return std::move(g.kernel);
        }
        const auto left = s.left ? std::optional{g.push({Op::left})} : std::nullopt;
        const auto right = g.push({Op::right});
        g.kernel.result = g.body(s, left, right);
        return std::move(g.kernel);
    } catch (const Unsupported&) {
        return {};
    }
}

} // namespace hap::transform

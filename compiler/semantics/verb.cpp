#include "semantics/lower.hpp"
#include "common/standard.hpp"
#include "common/host_calls.hpp"
#include "transform/bytes.hpp"
#include "transform/recurrence.hpp"
#include "transform/joins.hpp"

#include <algorithm>

namespace hap::sem {
Binding Builder::verb(const E& x) {
    if (const auto* read = bound(x))
        return get(*read, x->at);
    auto qualified = qualified_name(x);
    if (!qualified.empty()) {
        if (auto pos = aliases.find(qualified); pos != aliases.end())
            return get(pos->second, x->at);
        if (x->kind == Syntax::name || exists(qualified)) {
            auto result = get(qualified, x->at);
            if (!result.type.empty() && !result.verb())
                fail(x->at, "expected a verb " + qualified);
            return result;
        }
        if (module.starts_with("$std/") && qualified.starts_with("native.")) {
            if (auto* api = host::find(qualified))
                return make_verb(x, api->dyad());
            if (auto* helper = standard::provider(qualified))
                return make_verb(x, helper->dyad());
            qualified = standard::adapter_name(qualified);
        }
        if (auto* member = standard::lookup(qualified); member && !member->data())
            return make_verb(x, member->dyad());
        fail(x->at, "unknown qualified verb " + qualified);
    }
    if (x->kind == Syntax::focus)
        return view(x->args.front());
    bool dyad = false;
    if (x->kind == Syntax::lambda)
        dyad = contains(x->args[0], "⍺");
    if (x->kind == Syntax::modifier)
        dyad = x->text == "⌸" || x->text == "⌜" || x->text == "." || x->text == "⍥" || x->text == "∵";
    if (x->kind == Syntax::primitive)
        dyad = x->text != "√" && x->text != "¬" && x->text != "⍉" && x->text != "@" && x->text != "⍙" &&
               x->text != "⍰" && x->text != "↯" && x->text != "⊃" && x->text != "⊂";
    return make_verb(x, dyad);
}
Binding Builder::make_verb(const E& x, bool dyad) {
    Builder sub(*this, x->at.file.empty() ? x->at.location() : render(x), x->at);
    const auto& at = x->at;
    Binding left = dyad ? Binding(2) : Binding{}, right(3);
    if (x->kind == Syntax::lambda) {
        if (dyad)
            sub.bind("⍺", left, at);
        sub.bind("⍵", right, at);
        sub.finish(sub.value(x->args[0]));
    } else
        sub.finish(sub.apply(x, left, right, at));
    auto symbol = sub.fn.symbol;
    if (c.options.optimize)
        sub.fn.parameters = dyad ? ir::Function::Parameters::binary : ir::Function::Parameters::unary;
    auto env = publish(sub, at);
    Binding sig;
    if (dyad)
        sig = with(sig, "left", call("any", at), at);
    auto result = call("function", at, Arg::addr(symbol), env.arg(), sig.arg());
    result.type = "verb";
    if (c.options.optimize && (x->kind == Syntax::lambda || (!dyad && x->kind == Syntax::primitive)))
        result.body_index = c.program.functions.size() - 1;
    if (c.options.optimize && x->kind == Syntax::lambda && !dyad)
        result.lambda = x->args[0];
    if (c.options.optimize && x->kind == Syntax::field) {
        auto qualified = qualified_name(x);
        auto* item = standard::lookup(qualified);
        if (module.starts_with("$std/") && qualified.starts_with("native.")) {
            // A selected private primitive can have the same direct
            // valence as an adapter. Requests still need their closure.
            item = standard::provider(qualified);
            if (!item)
                item = standard::lookup(standard::adapter_name(qualified));
        }
        if (item && !item->request() && !item->data())
            result.body_index = c.program.functions.size() - 1;
    }
    if (x->kind == Syntax::primitive && dyad)
        result.primitive = x->text;
    if (x->kind == Syntax::modifier && x->text == "/" && x->labels.empty() &&
        x->args[0]->kind == Syntax::primitive) {
        const auto& g = x->args[0]->text;
        if (g == "+" || g == "⌊" || g == "⌈" || g == "∧" || g == "∨" || g == "⊻")
            result.fold = primitive(x->args[0], true);
    }
    return result;
}
Binding Builder::view(const E& x) {
    if (x->kind == Syntax::name && x->text == "_")
        return call("view", x->at);
    if (x->kind != Syntax::field && x->kind != Syntax::dynamic_field && x->kind != Syntax::bracket)
        fail(x->at, "expected a structural view");
    auto focus = view(x->args[0]);
    if (x->kind == Syntax::field)
        focus = call("focus", x->at, focus.arg(), {}, Arg::str(x->text));
    else if (x->kind == Syntax::dynamic_field)
        focus = call("dynamic_focus", x->at, focus.arg(), value(x->args[1]).arg());
    else
        for (size_t i = 0; i < x->labels.size(); ++i) {
            auto key = value(x->args[i + 1]);
            focus = call("focus", x->at, focus.arg(), key.arg(), Arg::str(x->labels[i]));
        }
    focus.type = "verb";
    return focus;
}
Binding Builder::modifier(const E& x, Binding a, Binding b, const Span& at) {
    const auto& op = x->text;
    const auto& f = x->args.front();
    auto monad = [&] {
        if (a)
            fail(at, op + " expects one argument");
    };
    auto dyad = [&] {
        if (!a)
            fail(at, op + " expects two arguments");
    };
    if (x->kind == Syntax::fork) {
        monad();
        auto right = apply(x->args[2], {}, b, at);
        auto left = apply(f, {}, b, at);
        return apply(x->args[1], left, right, at);
    }
    if (op == "⍨")
        return apply(f, b, a ? a : b, at);
    if (op == "∘") {
        monad();
        auto mid = apply(x->args[1], {}, b, at);
        return apply(f, {}, mid, at);
    }
    if (op == "⍥") {
        dyad();
        auto right = apply(x->args[1], {}, b, at);
        auto left = apply(x->args[1], {}, a, at);
        return apply(f, left, right, at);
    }
    if (op == "⊸") {
        monad();
        return apply(x->args[1], value(f), b, at);
    }
    if (op == "⟜") {
        monad();
        return apply(f, b, value(x->args[1]), at);
    }
    if (op == "∵") {
        if (f->text == "¬")
            monad();
        else {
            dyad();
            if (f->text != "∧" && f->text != "∨" && f->text != "⊻")
                fail(at, "unsupported bitwise verb");
        }
        auto out = call(!a               ? "bnot"
                        : f->text == "∧" ? "band"
                        : f->text == "∨" ? "bor"
                                         : "bxor",
                        at, a.arg(), b.arg());
        if (b.type == "i32" && (!a || a.type == b.type) && (!a || a.shape) && b.shape) {
            out.type = b.type;
            out.form = a.form || b.form;
            try {
                out.shape = a ? agree(*a.shape, *b.shape) : *b.shape;
            } catch (const std::invalid_argument&) {
            } // retain the original runtime shape fault
        }
        return out;
    }
    if (op == "/" || op == "/₂" || op == "\\") {
        if (op == "/₂" && a)
            fail(at, "pair reduction cannot have a seed");
        const auto axis = Arg::str(x->labels.empty() ? "" : x->labels[0]);
        std::string action = op == "/" ? "fold" : op == "/₂" ? "tree" : "scan";
        if (f->kind == Syntax::primitive) {
            auto name = std::string(primitive(f, true));
            if (name == "add" || name == "mul" || name == "sub" || name == "min" || name == "max" ||
                name == "and" || name == "or" || name == "xor") {
                auto out = call(action + "_" + name, at, a.arg(), b.arg(), axis);
                out.type = b.type;
                out.form = a.form || b.form;
                out.shape = b.shape;
                if (b.shape) {
                    try {
                        auto i = axis_index(*b.shape, axis.text);
                        if (action != "scan")
                            out.shape->erase(out.shape->begin() + static_cast<ptrdiff_t>(i));
                    } catch (const std::exception& e) {
                        fail(at, e.what());
                    }
                }
                return out;
            }
        }
        auto step = verb(f);
        auto params = with({}, "verb", step, at);
        if (c.options.optimize && action != "scan" && x->labels.empty() && !step.contract) {
            std::string plan;
            if (step.primitive == ",")
                plan = "plain";
            else if (step.body_index != unknown &&
                     (f->kind == Syntax::lambda || (step.equation && !step.effect && step.equation->left &&
                                                    step.equation->left->kind == Syntax::name &&
                                                    step.equation->right->kind == Syntax::name)))
                plan = transform::join_plan(c.program.functions.at(step.body_index));
            if (!plan.empty()) {
                auto out = call("join_" + action, at, a.arg(), b.arg(), params.arg());
                fn.code.back().args[4] = Arg::str(std::move(plan));
                c.program.notes.push_back(fn.title + "  single allocation concatenation");
                return out;
            }
        }
        if (c.options.optimize && c.options.kernels.complete() && a && action != "tree" &&
            x->labels.empty() && step.equation && step.body_index != unknown && !step.contract) {
            if (auto kernel = transform::recurrence(*step.equation, c.program.functions.at(step.body_index),
                                                    action == "scan", step.state_fields.get())) {
                kernel->symbol = c.fresh("recurrence");
                auto out = call(kernel->record() ? "record_reduce" : "step_reduce", at, a.arg(), b.arg(),
                                step.arg());
                fn.code.back().args[4] = Arg::addr(kernel->symbol);
                fn.code.back().args[5] =
                    kernel->record() ? Arg::str(kernel->layout()) : Arg::imm(kernel->shape.encode());
                c.program.notes.push_back(fn.title + "  ordered " + action + " with " + step.equation->name +
                                          " " + kernel->symbol);
                c.program.recurrences.push_back(std::move(*kernel));
                return out;
            }
        }
        if (!x->labels.empty())
            params = with(params, "axis", call("text", at, axis), at);
        auto out = call(action, at, a.arg(), b.arg(), params.arg());
        if (a && action == "fold" && x->labels.empty() && c.options.optimize && !step.contract &&
            !step.effect && step.body_index != unknown) {
            const auto& body = c.program.functions.at(step.body_index);
            if (body.parameters == ir::Function::Parameters::binary)
                fn.direct_folds.emplace(out.id, body.symbol);
        }
        return out;
    }
    if (op == "." && f->text == "+" && x->args[1]->text == "×") {
        dyad();
        auto out = call("contract", at, a.arg(), b.arg());
        out.form = a.form || b.form;
        out.type = b.type;
        if (a.shape && b.shape) {
            try {
                out.shape = contraction(*a.shape, *b.shape);
            } catch (const std::exception& e) {
                fail(at, e.what());
            }
        }
        return out;
    }
    if (op == "⌾") {
        monad();
        // A single positional selection needs only the key. Deeper
        // paths and first-class views retain their ordinary descriptor.
        if (c.options.optimize && x->args[1]->kind == Syntax::focus) {
            const auto& path = x->args[1]->args[0];
            if (path->kind == Syntax::bracket && path->labels.size() == 1 && path->labels[0].empty() &&
                path->args[0]->kind == Syntax::name && path->args[0]->text == "_") {
                auto key = value(path->args[1]);
                auto part = call("select", at, b.arg(), key.arg(), Arg::str(""));
                auto changed = apply(f, {}, part, at);
                return call("update_at", at, key.arg(), b.arg(), changed.arg());
            }
        }
        auto place = verb(x->args[1]);
        auto part = call("read_view", at, place.arg(), b.arg());
        auto changed = apply(f, {}, part, at);
        return call("update", at, place.arg(), b.arg(), changed.arg());
    }
    if (op == "¨" || op == "⌜" || op == "⌸") {
        if (op != "¨")
            dyad();
        if (c.options.optimize && op == "¨" && !a && f->kind == Syntax::lambda) {
            // Only a lexical read or a literal is invariant here. Calls,
            // references to either argument, and effects remain closures.
            const auto& cell = f->args[0];
            const bool capture = cell->kind == Syntax::name && cell->text != "⍺" && cell->text != "⍵";
            if (!cell->verb && (capture || cell->kind == Syntax::number || cell->kind == Syntax::text ||
                                cell->kind == Syntax::character || cell->kind == Syntax::bytes)) {
                const auto item = value(cell);
                c.program.notes.push_back(fn.title + "  constant cell fill");
                return call("fill", at, item.arg(), b.arg());
            }
        }
        auto fn_value = op == "¨" && f->kind == Syntax::primitive ? make_verb(f, bool(a)) : verb(f);
        if (op == "⌸" && !fn_value.fold.empty() && c.options.optimize) {
            const auto reduce = fn_value.fold == "add" ? "sum" : fn_value.fold;
            c.program.notes.push_back(fn.title + "  grouped " + reduce + " in encounter order");
            return call("group_" + reduce, at, a.arg(), b.arg(), fn_value.arg());
        }
        auto out = call(op == "¨"   ? "each"
                        : op == "⌜" ? "outer"
                                    : "by_key",
                        at, a.arg(), b.arg(), fn_value.arg());
        if (op == "¨" && c.options.optimize && !a && fn_value.body_index != unknown && !fn_value.contract &&
            !fn_value.effect &&
            c.program.functions.at(fn_value.body_index).parameters == ir::Function::Parameters::unary) {
            fn.segment_maps.emplace(out.id, c.program.functions.at(fn_value.body_index).symbol);
        }
        if (op == "⌜" && !fn_value.primitive.empty() && a.type == b.type && a.shape && b.shape &&
            a.shape->size() == 1 && b.shape->size() == 1) {
            const auto& g = fn_value.primitive;
            const bool number = a.type == "f32" || a.type == "f64" || a.type == "ℤ" || a.type == "i32";
            const bool comparable =
                number || a.type == "text" || a.type == "char" || a.type == "flag" || a.type == "ℚ";
            const bool compare = g == "=" || g == "≠" || g == "<" || g == "≤" || g == ">" || g == "≥";
            if ((compare && comparable) || (number && (g == "+" || g == "-" || g == "×" ||
                                                       (g == "÷" && (a.type == "f32" || a.type == "f64"))))) {
                // Invalid or mixed labels stay at the original call and source site.
                try {
                    out.shape = append(*a.shape, *b.shape);
                } catch (const std::invalid_argument&) {
                    return out;
                } catch (const std::overflow_error&) {
                    return out;
                }
                out.type = compare ? "flag" : a.type;
                out.form = a.form || b.form;
                if (c.options.optimize)
                    fn.outer.emplace(out.id, ir::Outer{g, a.type, *out.shape});
            }
        }
        return out;
    }
    if (op == "⍣" || op == "⌺") {
        monad();
        auto n = value(x->args[1]);
        if (f->kind == Syntax::name && !f->verb)
            fail(at, "expected a verb");
        auto fn_value = verb(f);
        if (op == "⍣" && c.options.optimize && b.shape && !b.form) {
            if (auto fast = iteration(fn_value, n, b, at))
                return fast;
        }
        if (op == "⌺" && !fn_value.fold.empty() && c.options.optimize) {
            // Keep the callable until a later pass proves the input representation.
            return call("window_" + fn_value.fold, at, fn_value.arg(), b.arg(), n.arg());
        }
        return call(op == "⍣" ? "iterate" : "window", at, fn_value.arg(), b.arg(), n.arg());
    }
    if (op == "⍤") {
        // Rank supplies the actual valence of an ambivalent primitive.
        auto step = f->kind == Syntax::primitive ? make_verb(f, bool(a)) : verb(f);
        if (c.options.optimize && !a && f->kind == Syntax::primitive && f->text == "⌽" &&
            x->args.size() == 2 && x->args[1]->kind == Syntax::number && x->args[1]->text == "1") {
            auto out = call("reverse_rows", at, step.arg(), b.arg());
            out.type = b.type;
            out.form = b.form;
            out.shape = b.shape;
            return out;
        }
        if (c.options.optimize && c.options.kernels.complete() && !a && x->args.size() == 2 &&
            x->args[1]->kind == Syntax::number && x->args[1]->text == "1" && step.body_index != unknown &&
            step.equation && !step.equation->left && step.equation->right->kind == Syntax::name) {
            if (auto map = transform::byte_map(c.program.functions.at(step.body_index))) {
                map->symbol = c.fresh("byte_map");
                auto out = call("byte_rank", at, step.arg(), b.arg(), Arg::addr(map->symbol));
                fn.code.back().args[4] = Arg::imm(map->dimensions());
                c.program.notes.push_back(fn.title + "  ⍤1 packed byte fields and table lookup " +
                                          map->symbol);
                c.program.byte_maps.push_back(std::move(*map));
                return out;
            }
        }
        auto params = with({}, "verb", step, at);
        auto rank = value(x->args[1]);
        params = with(params, "left", rank, at);
        params = with(params, "right", x->args.size() == 3 ? value(x->args[2]) : rank, at);
        return call("rank", at, a.arg(), b.arg(), params.arg());
    }
    fail(at, "unsupported derived verb " + render(x));
}
} // namespace hap::sem

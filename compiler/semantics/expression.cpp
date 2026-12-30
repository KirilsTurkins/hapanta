#include "semantics/lower.hpp"
#include "semantics/packing.hpp"
#include "common/literal.hpp"
#include "common/binary.hpp"
#include "common/standard.hpp"
#include "common/host_calls.hpp"
#include "transform/literal.hpp"
#include "transform/recurrence.hpp"
#include "common/launch_io.hpp"

#include <algorithm>
#include <charconv>

namespace hap::sem {
Binding Builder::literal(const E& x) {
    Binding out;
    switch (x->kind) {
    case Syntax::number: {
        Number n;
        try {
            n = number(x->text);
        } catch (const std::invalid_argument& e) {
            fail(x->at, e.what());
        }
        out = call("number", x->at, Arg::imm(n.bits), n.exact.empty() ? Arg{} : Arg::str(n.exact),
                   Arg::str(n.form));
        out.type = n.form;
        break;
    }
    case Syntax::character:
    case Syntax::text:
    case Syntax::bytes: {
        const auto kind = x->kind == Syntax::text ? 0 : x->kind == Syntax::character ? 1 : 2;
        out = call("text", x->at, Arg::str(x->text), Arg::imm(kind));
        out.type = kind == 0 ? "text" : kind == 1 ? "char" : "u8";
        if (kind == 2) {
            out.shape = Shape{{"", x->text.size(), {}}};
            return out;
        }
        break;
    }
    default:
        if (x->text == "true" || x->text == "false") {
            out = call("flag", x->at, Arg::imm(x->text == "true"));
            out.type = "flag";
        } else {
            out = call("form", x->at, Arg::str(x->text));
            out.type = x->text;
            out.form = true;
        }
    }
    out.shape = Shape{};
    return out;
}
void Builder::remember(const Binding& b) {
    if (!b || !b.shape || b.form || !c.options.optimize)
        return;
    if (b.type == "ℤ")
        fn.integers.try_emplace(b.id, *b.shape);
    if (b.type == "u8")
        fn.byte_ranks.try_emplace(b.id, b.shape->size());
    if (b.type == "ℚ" && b.shape->empty())
        fn.rational_scalars.push_back(b.id);
    if (b.type != "f32" && b.type != "f64" && b.type != "i32")
        return;
    const auto type = b.type == "f32"   ? ir::Element::f32
                      : b.type == "f64" ? ir::Element::f64
                                        : ir::Element::i32;
    fn.dense.try_emplace(b.id, ir::Dense{type, *b.shape});
}
Binding Builder::value(const E& x) {
    if (x && !device_inputs.empty() && x->kind == Syntax::name)
        for (const auto& [name, input] : device_inputs)
            if (x->text == name)
                return input;
    const bool marked = x && x->gpu;
    const auto before = requests;
    auto result = marked && local_device() ? region(x) : Binding{};
    if (!result)
        result = expression_value(x);
    if (marked && requests != before)
        fail(x->at, "a GPU region cannot perform a request");
    if (marked && (result.type == "request" || result.verb() || result.effect))
        fail(x->at, "a GPU region requires pure data");
    remember(result);
    return result;
}
Binding Builder::expression_value(const E& x) {
    if (!x)
        return {};
    if (x->verb)
        return verb(x);
    const auto& at = x->at;
    if (const auto* read = bound(x))
        return get(*read, at);
    switch (x->kind) {
    case Syntax::name:
        if (builtin_form(x->text) || x->text == "true" || x->text == "false")
            return literal(x);
        return get(x->text, at);
    case Syntax::wildcard:
    case Syntax::number:
    case Syntax::text:
    case Syntax::character:
    case Syntax::bytes:
        return literal(x);
    case Syntax::call: {
        const auto& v = x->args[0];
        if (v->text == "∷" && !x->args[1] && contains(x->args[2], "⎕"))
            fail(at, "a form query cannot perform a request");
        const auto before = requests;
        auto right = value(x->args[2]);
        if (c.options.optimize && calls(x, "⍕") && x->args[1] && x->args[1]->kind == Syntax::name &&
            x->args[1]->text == "text") {
            auto out = call("utf8", at, {}, right.arg(),
                            Arg::str(std::string(packing_tags, sizeof(packing_tags) - 1)));
            fn.code.back().args[3] = Arg::str(fault_site(x));
            out.type = "record";
            out.shape = Shape{};
            return out;
        }
        auto left = value(x->args[1]);
        if (calls(x, "∷") && !left && requests != before)
            fail(at, "a form query cannot perform a request");
        return apply(v, left, right, at, at.file.empty() ? std::string{} : render(x), x->gpu);
    }
    case Syntax::computed_record: {
        Binding fields;
        bool all = true;
        for (size_t i = 0; i < x->args.size(); ++i) {
            const auto& item = x->args[i];
            const bool named = item->kind == Syntax::named_item;
            auto key =
                named ? value(item->args[0]) : call("text", item->at, Arg::str(x->labels[i]), Arg::imm(0));
            auto data = value(named ? item->args[1] : item);
            fields = call("named_field", item->at, fields.arg(), data.arg(), key.arg());
            all &= data.form;
        }
        auto out = call("record", at, fields.arg());
        out.form = all;
        out.type = "record";
        out.shape = Shape{};
        return out;
    }
    case Syntax::record: {
        Binding fields;
        bool all = !x->args.empty();
        bool pair = x->labels.size() == 2;
        transform::NumericFields numeric;
        std::vector<ir::StateField> state;
        for (size_t i = 0; i < x->labels.size(); ++i) {
            auto item = value(x->args[i]);
            all &= item.form;
            pair &= item.type == "ℤ" && item.shape && item.shape->empty();
            if (all && c.options.optimize && item.shape && item.shape->empty() &&
                (item.type == "i32" || item.type == "f32" || item.type == "f64"))
                numeric.emplace(x->labels[i], item.type);
            if (all && c.options.optimize && item.shape && item.shape->empty() &&
                scalar_width(scalar_type(item.type)) && x->args.size() <= max_state_fields)
                state.push_back({x->labels[i], scalar_type(item.type)});
            fields = with(fields, x->labels[i], item, at);
        }
        auto out = call("record", at, fields.arg());
        out.form = all;
        if (all && pair)
            out.integer_pair = ir::pair_fields(x->labels[0], x->labels[1]);
        if (all && !numeric.empty())
            out.numeric_fields = std::make_shared<const transform::NumericFields>(std::move(numeric));
        if (all && !state.empty() && state.size() == x->labels.size()) {
            std::sort(state.begin(), state.end(), [](auto& a, auto& b) { return a.name < b.name; });
            out.state_fields = std::make_shared<const std::vector<ir::StateField>>(std::move(state));
        }
        out.type = x->labels.empty() ? "unit" : "record";
        out.shape = Shape{};
        return out;
    }
    case Syntax::stack:
    case Syntax::strand: {
        // Large constant tables are data even in the reference build. Avoid
        // allocating a local and an instruction for every constant element.
        if (c.options.optimize || x->args.size() >= 128)
            if (auto literal = transform::literal_array(x)) {
                const auto length = literal->bytes.size();
                auto out = call("array_literal", at, Arg::str(std::move(literal->bytes)), Arg::imm(length),
                                Arg::str(literal->type));
                out.type = std::move(literal->type);
                out.shape = std::move(literal->shape);
                ++c.program.literal_arrays;
                return out;
            }
        Binding list, first;
        const bool strand = x->kind == Syntax::strand;
        for (const auto& child : x->args) {
            auto item = value(child);
            if (strand && item.shape && !item.shape->empty())
                fail(child->at, "strand elements must be scalar");
            if (!first)
                first = item;
            else if (item.shape && first.shape && *item.shape != *first.shape)
                fail(child->at, "unequal cell shapes in stack");
            list = call("push", child->at, list.arg(), item.arg());
        }
        auto out = call("stack", at, list.arg(), Arg::imm(strand));
        out.type = first.type;
        out.form = first.form;
        if (first.shape || !first) {
            auto s = first.shape.value_or(Shape{});
            s.insert(s.begin(), Axis{"", x->args.size(), {}});
            out.shape = std::move(s);
        }
        return out;
    }
    case Syntax::dynamic_field: {
        auto base = value(x->args[0]);
        auto name = value(x->args[1]);
        return call("dynamic_field", at, base.arg(), name.arg());
    }
    case Syntax::field: {
        auto qualified = qualified_name(x);
        if (auto pos = aliases.find(qualified); pos != aliases.end())
            return get(pos->second, at);
        if (exists(qualified))
            return get(qualified, at);
        if (auto* member = standard::lookup(qualified)) {
            if (!member->data())
                return verb(x);
            auto out = call(std::string(member->target), at);
            out.type = "record";
            out.form = member->signature == standard::Signature::form;
            out.shape = Shape{};
            return out;
        }
        auto base = value(x->args[0]);
        auto out = call("field", at, base.arg(), {}, Arg::str(x->text));
        if (base.form_info && (x->text == "element" || x->text == "cell")) {
            out.form = true;
            if (x->text == "element")
                out.shape = Shape{};
        }
        return out;
    }
    case Syntax::bracket:
        return bracket(x);
    case Syntax::label: {
        auto base = value(x->args[0]);
        std::string labels;
        for (auto& name : x->labels)
            labels += (labels.empty() ? "" : ",") + name;
        auto out = call("label", at, base.arg(), {}, Arg::str(labels));
        out.type = base.type;
        out.form = base.form;
        out.shape = base.shape;
        if (out.shape) {
            if (out.shape->size() != x->labels.size())
                fail(at, "axis label count does not equal rank");
            for (size_t i = 0; i < x->labels.size(); ++i) {
                auto& name = (*out.shape)[i].name;
                if (!name.empty() && name != x->labels[i])
                    fail(at, "conflicting axis labels");
                name = x->labels[i];
            }
        }
        return out;
    }
    case Syntax::range: {
        auto lo = value(x->args[0]), hi = value(x->args[1]);
        auto out = call("range", at, lo.arg(), hi.arg());
        out.form = lo.form || hi.form;
        return out;
    }
    default:
        fail(at, "expected data");
    }
}
Binding Builder::dimension(Binding f, const E& dim, std::string name) {
    Binding n;
    Axis axis{std::move(name), unknown, {}};
    if (dim->kind == Syntax::name) {
        link(axis.name.empty() ? hir::Edge::axis : hir::Edge::extent, dim->at);
        if (axis.name.empty())
            axis.name = dim->text;
        else
            axis.variable = dim->text;
    } else if (dim->kind == Syntax::number) {
        const auto& t = dim->text;
        auto [p, ec] = std::from_chars(t.data(), t.data() + t.size(), axis.length);
        if (ec != std::errc{} || p != t.data() + t.size() || axis.length > INT64_MAX)
            fail(dim->at, "invalid dimension");
        n = value(dim);
    } else if (dim->kind != Syntax::wildcard) {
        // A bare name denotes an axis or an extent variable as before.
        // An expression (including +n) supplies a concrete length from
        // this scope. The static shape only knows its rank and labels.
        const auto before = requests;
        n = value(dim);
        if (before != requests)
            fail(dim->at, "a form dimension cannot perform a request");
        if (dim->kind == Syntax::range || n.form || (n.shape && !n.shape->empty()) ||
            (!n.type.empty() && n.type != "ℤ"))
            fail(dim->at, "a computed dimension needs one ℤ length");
    }
    auto out = call("dimension", dim->at, f.arg(), n.arg(), Arg::str(axis.name + ":" + axis.variable));
    out.form = true;
    out.type = f.type;
    out.integer_pair = f.integer_pair;
    if (f.shape) {
        out.shape = *f.shape;
        out.shape->push_back(axis);
        try {
            validate(*out.shape);
        } catch (const std::exception& e) {
            fail(dim->at, e.what());
        }
    }
    return out;
}
Binding Builder::bracket(const E& x) {
    auto base = value(x->args[0]);
    for (size_t i = 0; i < x->labels.size(); ++i) {
        auto& item = x->args[i + 1];
        if (base.form)
            base = dimension(base, item, x->labels[i]);
        else {
            auto selector = value(item);
            auto out = call("select", x->at, base.arg(), selector.arg(), Arg::str(x->labels[i]));
            out.type = base.type;
            out.form = base.form || selector.form;
            const bool integer =
                selector.type == "ℤ" || (binary_width(selector.type) && !selector.type.starts_with("f"));
            if (base.shape && selector.shape && (integer || selector.type == "flag")) {
                auto axes = *base.shape;
                try {
                    const auto axis = axis_index(axes, x->labels[i]);
                    if (integer && selector.shape->empty())
                        axes.erase(axes.begin() + static_cast<ptrdiff_t>(axis));
                    else {
                        axes[axis].length = selector.type == "flag" ? unknown : volume(*selector.shape);
                        axes[axis].variable.clear();
                    }
                } catch (const std::exception& e) {
                    fail(x->at, e.what());
                }
                out.shape = std::move(axes);
            }
            base = std::move(out);
        }
    }
    return base;
}

Binding Builder::apply(const E& v, Binding a, Binding b, const Span& at, std::string display, bool gpu) {
    if (v->kind == Syntax::modifier || v->kind == Syntax::fork)
        return modifier(v, a, b, at);
    if (v->kind == Syntax::primitive) {
        auto name = std::string(primitive(v, bool(a)));
        if (name == "perform") {
            if (!allow_requests)
                fail(at, "⎕ outside a request equation");
            if (++requests > 1)
                fail(at, "only one ⎕ performance is allowed per statement");
        }
        if (name == "right")
            return b;
        if (name == "left")
            return a;
        if (name == "take" && a.form && a.shape && !a.shape->empty())
            name = "mix_as";

        auto out = call(name, at, a.arg(), b.arg());
        if (!display.empty())
            fn.code.back().args[3] = Arg::str(at.location() + "  " + display);
        if (name == "perform" && b.reply) {
            out.type = b.reply->type;
            out.shape = b.reply->shape;
        } else if (name == "shared") {
            out.type = "request";
            out.shape = Shape{};
        } else if (name == "stateful") {
            if (b.form || (!b.type.empty() && !b.verb()))
                fail(at, "dyadic ⍠ requires a step verb");
            out.type = "verb";
            out.effect = true;
            out.shape = Shape{};
        } else if (name == "field_names") {
            out.type = "text";
            out.shape = Shape{{"", unknown, {}}};
        } else if (name == "show") {
            out.type = "text";
            out.shape = Shape{};
        } else if (name == "probe" || name == "form_info" || name == "mix_as" || name == "represent") {
            out.form_info = name == "form_info";
            out.type = "record";
            out.shape = Shape{};
        } else if (name == "axes") {
            out.type = "text";
            out.shape = Shape{{"", b.shape ? (named(*b.shape) ? b.shape->size() : 0) : unknown, {}}};
        } else if (name == "rename_axes" || name == "permute") {
            out.type = b.type;
            out.form = b.form;
            // Dynamic labels and permutations cannot inherit the input
            // shape. Clearing the labels does preserve all extents.
            if (name == "rename_axes" && b.shape && a.shape && a.shape->size() == 1 &&
                !a.shape->front().length) {
                out.shape = b.shape;
                for (auto& axis : *out.shape)
                    axis.name.clear();
            }
        } else if (name == "pack_bytes") {
            out.type = "u8";
            out.form = b.form;
            const auto width = binary_width(b.type);
            if (b.type == "text")
                out.shape = Shape{{"", unknown, {}}};
            else if (b.shape && width) {
                try {
                    out.shape = byte_shape(*b.shape, width);
                } catch (const std::invalid_argument&) {
                } catch (const std::overflow_error&) {
                }
            }
        } else if (name == "widen") {
            out.type = "ℤ";
            out.form = b.form;
            out.shape = b.shape;
        } else if (name == "decode" && a.form &&
                   (a.type == "text" || a.type == "char" ||
                    (a.type == "u32" && (b.type == "text" || b.type == "char")))) {
            out.type = a.type;
            out.form = b.form;
            if (a.type == "text")
                out.shape = Shape{};
            else if (b.type == "text")
                out.shape = Shape{{"", unknown, {}}};
            else if (!b.type.empty())
                out.shape = b.shape;
        } else if (name == "decode" && a.form && binary_width(a.type)) {
            out.type = a.type;
            out.form = b.form;
            if ((a.type != "u32" || !b.type.empty()) && b.shape && !b.shape->empty())
                out.shape = Shape(b.shape->begin(), b.shape->end() - 1);
        } else if (name == "box") {
            out.type = "box";
            out.form = b.form;
            out.shape = Shape{};
        } else if (name == "open") {
            out.form = b.form;
        } else if (name == "seal_box") {
            out.type = "sealed";
            out.form = b.form;
            out.shape = Shape{};
        } else if (name == "seal_open") {
            out.form = b.form;
        } else if (name == "type") {
            out.type = b.type;
            out.shape = b.shape;
            out.form = true;
        } else if (name == "check") {
            out.type = b.type;
            out.shape = b.shape;
        } else if (name == "same" || name == "different" || name == "accepts") {
            out.type = "flag";
            out.shape = Shape{};
        } else if (name == "take" && a.form && !a.shape) {
            // A form parameter can be a scalar count query or a target
            // array. Resolve it from the actual form at the call site.
        } else if (name == "reshape" || name == "ravel" || name == "transpose" || name == "repeat" ||
                   name == "take" || name == "drop" || name == "rotate" || name == "reverse") {
            out.type = b.type;
            out.form = a.form || b.form;
            // Keep the rank through data movement. A dynamic extent is
            // still useful, but cannot license skipping shape checks.
            if (name == "reshape") {
                if (a.shape && a.shape->size() <= 1) {
                    const auto rank = a.shape->empty() ? 1 : a.shape->front().length;
                    if (rank <= 128)
                        out.shape = Shape(rank, {"", unknown, {}});
                }
            } else if (name == "ravel") {
                out.shape = Shape{{"", unknown, {}}};
            } else if (b.shape) {
                out.shape = *b.shape;
                if (name == "transpose")
                    std::reverse(out.shape->begin(), out.shape->end());
                else if ((name == "take" || name == "drop" || name == "repeat") && !out.shape->empty()) {
                    auto& leading = out.shape->front();
                    leading.length = unknown;
                    leading.variable.clear();
                }
            }
        } else if (name == "power" || name == "factorial" || name == "choose" || name == "residue") {
            out.type = name == "power" ? a.type : b.type;
            out.form = a.form || b.form;
        } else if (name == "iota" || name == "where" || name == "typed_where") {
            out.type = name == "typed_where" ? a.type : "ℤ";
            out.form = b.form;
            out.shape = Shape{{"", unknown, {}}};
        } else if (name == "insert_up" || name == "insert_down") {
            out.type = "ℤ";
            out.form = a.form || b.form;
            out.shape = b.shape;
        } else if (name == "length") {
            out.type = "ℤ";
            out.shape = Shape{};
        } else if (name == "equal" || name == "ne" || name == "lt" || name == "gt" || name == "le" ||
                   name == "ge" || name == "and" || name == "or" || name == "xor" || name == "not") {
            out.type = "flag";
            out.form = a.form || b.form;
            if ((!a || a.shape) && b.shape) {
                try {
                    out.shape = a ? agree(*a.shape, *b.shape) : *b.shape;
                } catch (const std::exception& e) {
                    fail(at, e.what());
                }
            }
        } else if (name == "arrow" || name == "effect_arrow" || (name == "union" && a.form && b.form)) {
            out.form = true;
        } else if (name == "add" || name == "sub" || name == "mul" || name == "div" || name == "min" ||
                   name == "max" || name == "neg" || name == "abs" || name == "root" || name == "sign") {
            if (a && !a.type.empty() && !b.type.empty() && a.type != b.type && a.type != "·" &&
                b.type != "·" && !((a.type == "ℤ" || a.type == "ℚ") && (b.type == "ℤ" || b.type == "ℚ")))
                fail(at, "incompatible operands " + a.type + " and " + b.type);
            out.type = b.type;
            if ((name == "div" && b.type == "ℤ") || a.type == "ℚ")
                out.type = "ℚ";
            out.form = a.form || b.form;
            if ((!a || a.shape) && b.shape) {
                try {
                    out.shape = a ? agree(*a.shape, *b.shape) : *b.shape;
                } catch (const std::exception& e) {
                    fail(at, e.what());
                }
            }
        }
        return out;
    }
    auto name = bound(v) ? std::string{} : qualified_name(v);
    if (module.starts_with("$std/") && name.starts_with("native.")) {
        if (auto* api = host::find(name)) {
            if (module != api->owner)
                fail(at, "system operation outside its owning module " + name);
            if (api->dyad() != bool(a))
                fail(at, "invalid system operation valence " + name);
            if (a.form || b.form)
                fail(at, "a form query cannot perform a request");
            auto out = call("system", at, a.arg(), b.arg(), Arg::addr(std::string(api->symbol)));
            fn.code.back().args[4] = Arg::imm(host::index(*api));
            out.type = "request";
            return out;
        }
        if (auto* helper = standard::provider(name)) {
            if (helper->dyad() != bool(a))
                fail(at, "invalid native operation valence " + name);
            auto out = call(std::string(helper->target), at, a.arg(), b.arg());
            if (helper->request())
                out.type = "request";
            return out;
        }
        auto public_name = standard::adapter_name(name);
        if (public_name.empty())
            fail(at, "unknown native operation " + name);
        name = std::move(public_name);
    }
    if (name.starts_with("std.") && !aliases.contains(name)) {
        const auto* member = standard::lookup(name);
        if (!a && member && launch_io::accepts(member->target)) {
            if (b.form)
                fail(at, "a request requires concrete input");
            auto result = call("io", at, {}, b.arg(), Arg::str(std::string(member->target)));
            result.type = "request";

            return result;
        }
        if (member && !member->data() && member->dyad() == bool(a)) {
            auto out = call(std::string(member->target), at, a.arg(), b.arg());
            if (member->request())
                out.type = "request";
            return out;
        }
        fail(at, "unsupported standard verb or valence " + name);
    }
    auto function = verb(v);
    // A direct assertion can carry its lexical call site even when optimized.
    // The test library owns all interpretation and rendering of this field.
    if (a && !a.form && (name == "std.dev.test.Verify" || name == "std.dev.test.Step")) {
        auto site = call("text", at, Arg::str(at.location()), Arg::imm(0));
        a = with(a, "site", site, at);
    }
    if (function.equation) {
        check_arguments(*function.equation, a, b, at);
        if (gpu && !function.equation->gpu)
            place(function, *function.equation, at);
        if (!function.contract)
            c.resolutions.insert_or_assign(v.get(), function.equation);
    }
    const bool query = function.forms.query(bool(a), a.form, b.form);
    if (function.effect && query)
        fail(at, "a form query cannot invoke a request");
    if (function.equation && function.body_index != unknown) {
        if (auto expanded = inline_integer(function, a, b, at))
            return expanded;
        // Keep short, checked conversions visible to the layout and
        // borrow passes. Copy the original sites, including the input
        // check. No destructuring, captures, branches or effects.
        const auto& eq = *function.equation;
        const auto& body = c.program.functions.at(function.body_index);
        const auto& code = body.code;
        if (!a && !eq.left && eq.right->kind == Syntax::name && !function.effect && !function.contract) {
            if (auto tags = text_tags(body); !tags.empty()) {
                auto out = call("utf8", at, {}, b.arg(), Arg::str(std::move(tags)));
                fn.code.back().args[3] = code[0].args[3];
                out.type = "record";
                out.shape = Shape{};
                return out;
            }
        }
        if (!a && !eq.left && eq.right->kind == Syntax::name && !function.effect && !function.contract &&
            code.size() == 2 && code[0].target == "hp_show" && code[0].args[1].id() == 3 &&
            code[1].action == ir::Action::finish && code[1].args[0].id() == code[0].result) {
            auto shown = call("show", at, {}, b.arg());
            fn.code.back().args[3] = code[0].args[3];
            shown.type = "text";
            shown.shape = Shape{};
            return shown;
        }
        if (!a && !eq.left && eq.right->kind == Syntax::name && !function.effect && !function.contract &&
            code.size() >= 2 && code.size() <= 6 && code.back().action == ir::Action::finish &&
            code.back().args[0].id() == code[code.size() - 2].result &&
            (code[code.size() - 2].target == "hp_pack_bytes" || code[code.size() - 2].target == "hp_decode" ||
             code[code.size() - 2].target == "hp_widen") &&
            std::all_of(code.begin(), code.end() - 1, [](const auto& op) {
                if (op.action != ir::Action::call)
                    return false;
                if (op.target != "hp_form" && op.target != "hp_dimension" && op.target != "hp_check" &&
                    op.target != "hp_pack_bytes" && op.target != "hp_decode" && op.target != "hp_widen")
                    return false;
                for (auto& arg : op.args)
                    if (arg.kind == Arg::Kind::value && arg.id() < 3)
                        return false;
                return true;
            })) {
            std::vector<ir::Id> ids(body.values + 1);
            ids[3] = b.id;
            for (auto it = code.begin(); it != code.end() - 1; ++it) {
                auto copy = *it;
                for (auto& arg : copy.args)
                    if (arg.kind == Arg::Kind::value)
                        arg = Arg::value(ids.at(arg.id()));
                ids.at(copy.result) = ++fn.values;
                copy.result = fn.values;
                fn.code.push_back(std::move(copy));
            }
            return Binding{fn.values, {}, query};
        }
    }
    // A lexical alias of a pure library primitive is often passed to
    // other verbs as well. Inline only a direct call with the original
    // valence. Preserve the declaration site for any native fault.
    if (!function.equation && !function.lambda && !function.contract && function.body_index != unknown) {
        const auto& code = c.program.functions.at(function.body_index).code;
        if (code.size() == 2 && code[0].target.starts_with("hp_std_") &&
            code[0].args[0].id() == (a ? 2u : 0u) && code[0].args[1].id() == 3 &&
            code[0].args[2].kind == Arg::Kind::null && code[1].action == ir::Action::finish &&
            code[1].args[0].id() == code[0].result) {
            auto out = call(code[0].target.substr(3), at, a.arg(), b.arg());
            fn.code.back().args[3] = code[0].args[3];
            return out;
        }
    }
    // A non-overloaded, pure scalar equation with a known floating
    // kernel can enter the caller's arithmetic graph. Dynamic agreement,
    // overloaded verbs, result contracts and checked bodies stay intact.
    const bool uniform = a && a.shape && b.shape && (a.shape->empty() != b.shape->empty());
    if (!function.map.empty() && !a.form && !b.form && b.shape && (!b.shape->empty() || uniform) &&
        (b.type == "f32" || b.type == "f64") &&
        (!a || (a.type == b.type && (a.shape == b.shape || uniform)))) {
        remember(a);
        remember(b);
        auto direct = call("dense_map_" + b.type, at, a.arg(), b.arg(), Arg::addr(function.map));
        direct.type = b.type;
        direct.shape = b.shape->empty() ? a.shape : b.shape;
        return direct;
    }
    if (!a && function.widenings && !b.form) {
        for (const auto& [field, destination] : *function.widenings)
            if (!destination.empty())
                return call("widen_tag", at, function.arg(), b.arg(), Arg::str(field + '\0' + destination));
    }
    auto out = call("call", at, function.arg(), a.arg(), b.arg());
    if (c.options.optimize && !function.effect && !function.contract && function.equation &&
        bool(a) == bool(function.equation->left)) {
        if (function.body_index != unknown) {
            const auto& body = c.program.functions.at(function.body_index);
            if (body.parameters != ir::Function::Parameters::other || function.byte_table != unknown)
                fn.direct_calls.emplace(out.id, body.symbol);
            // A guarded scalar entry can coexist with a word map
            // embedded in a surrounding vector recurrence.
            if (body.parameters == ir::Function::Parameters::other || paired_pattern(body.parameters))
                if (auto kernel = transform::word_map(*function.equation, body))
                    fn.word_helpers.emplace(out.id,
                                            std::make_shared<const ir::Recurrence>(std::move(*kernel)));
        } else if (auto found = c.form_bodies.find(function.equation); found != c.form_bodies.end())
            fn.direct_calls.emplace(out.id, found->second);
    }
    if (a && !function.pack_tag.empty())
        pack_calls.emplace(out.id, function.pack_tag);
    if (!a && !function.expansion.empty())
        fn.byte_chunks.emplace(out.id, function.expansion);
    if (c.options.optimize && !a && !function.effect && !function.contract && function.equation &&
        !function.equation->left && function.body_index != unknown) {
        const auto& body = c.program.functions.at(function.body_index);
        if (std::ranges::any_of(body.code, [](const auto& step) { return step.target == "hp_insert_up"; }))
            fn.table_calls.emplace(out.id, body.symbol);
    }
    out.form = query;
    if (function.effect) {
        out.type = "request";
        out.reply = function.reply;
    }
    if (auto match = c.records.find(function.equation); match != c.records.end()) {
        const auto& pattern = match->second;
        if (pattern.kind == ir::RecordOp::Kind::pair && a.type == "ℤ" && b.type == "ℤ") {
            if (a.form && b.form && a.shape && b.shape && a.shape->empty() && b.shape->empty()) {
                out.integer_pair = pattern.fields;
                out.shape = Shape{};
                out.type = "record";
            } else if (!out.form)
                fn.records.emplace(out.id, pattern);
        } else if (pattern.kind == ir::RecordOp::Kind::total && !out.form) {
            fn.records.emplace(out.id, pattern);
        }
    }
    return out;
}
} // namespace hap::sem

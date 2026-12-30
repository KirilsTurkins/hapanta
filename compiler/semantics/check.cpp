#include "semantics/lower.hpp"

#include <algorithm>

namespace hap::sem {
bool calls(const E& x, std::string_view op) {
    return x && x->kind == Syntax::call && x->args[0]->kind == Syntax::primitive && x->args[0]->text == op;
}
bool contains(const E& x, std::string_view name) {
    if (!x)
        return false;
    if (x->kind == Syntax::name && x->text == name)
        return true;
    if (x->kind == Syntax::lambda)
        return false;
    for (const auto& a : x->args)
        if (contains(a, name))
            return true;
    return false;
}

const char* primitive(const E& v, bool dyad) {
    struct Primitive {
        std::string_view glyph;
        const char *one, *two;
    };
    static constexpr Primitive names[] = {{"+", "right", "add"},
                                          {"-", "neg", "sub"},
                                          {"×", "sign", "mul"},
                                          {"÷", "recip", "div"},
                                          {"∣", "abs", "residue"},
                                          {"⌊", "floor", "min"},
                                          {"⌈", "ceil", "max"},
                                          {"⋆", "exp", "power"},
                                          {"√", "root", nullptr},
                                          {"⍟", "log", "logbase"},
                                          {"∑", "single_round", "single_round"},
                                          {"!", "factorial", "choose"},
                                          {"=", nullptr, "equal"},
                                          {"≠", "firsts", "ne"},
                                          {"<", nullptr, "lt"},
                                          {"≤", nullptr, "le"},
                                          {">", nullptr, "gt"},
                                          {"≥", nullptr, "ge"},
                                          {"≡", nullptr, "same"},
                                          {"≢", "length", "different"},
                                          {"∧", nullptr, "and"},
                                          {"∨", nullptr, "or"},
                                          {"⊻", nullptr, "xor"},
                                          {"¬", "not", nullptr},
                                          {"∷", "type", "check"},
                                          {"⍰", "form_info", "accepts"},
                                          {"↯", "raise", nullptr},
                                          {"⊩", "bind_extents", "bind_extents"},
                                          {"⎕", "perform", nullptr},
                                          {"⍕", "show", "represent"},
                                          {"⍞", "shared", "shared"},
                                          {"⊣", nullptr, "left"},
                                          {"⊢", nullptr, "right"},
                                          {"⍴", "shape", "reshape"},
                                          {"⍳", "iota", "lookup"},
                                          {"⍸", "where", "typed_where"},
                                          {",", "ravel", "join"},
                                          {"⍪", "column", "columns"},
                                          {"⊂", "box", "seal_box"},
                                          {"⊃", "open", "seal_open"},
                                          {"↑", "mix", "take"},
                                          {"↓", "split", "drop"},
                                          {"⌽", "reverse", "rotate"},
                                          {"⍉", "transpose", "permute"},
                                          {"@", "axes", "rename_axes"},
                                          {"⍙", "field_names", "probe"},
                                          {"▽", nullptr, "repeat"},
                                          {"⍋", "up", "insert_up"},
                                          {"⍒", "down", "insert_down"},
                                          {"∊", nullptr, "member"},
                                          {"∪", "unique", "union"},
                                          {"∩", nullptr, "intersection"},
                                          {"∖", nullptr, "without"},
                                          {"⍷", nullptr, "search"},
                                          {"⊆", nullptr, "cut"},
                                          {"⊐", "classify", nullptr},
                                          {"⊒", "occurrences", nullptr},
                                          {"⊔", "groups", "group_values"},
                                          {"⊤", "pack_bytes", "encode"},
                                          {"⊥", "widen", "decode"},
                                          {"→", nullptr, "arrow"},
                                          {"⇝", nullptr, "effect_arrow"}};
    for (const auto& entry : names) {
        if (entry.glyph != v->text)
            continue;
        if (const auto result = dyad ? entry.two : entry.one)
            return result;
        fail(v->at, "wrong number of arguments for " + v->text);
    }
    if (v->text == "⍠") {
        if (dyad)
            return "stateful";
        fail(v->at, "⍠ declares a seal at module scope");
    }
    fail(v->at, "unsupported primitive " + v->text);
}
namespace {
using Aliases = std::map<std::string, E, std::less<>>;
E expand(E x, const Aliases& forms) {
    for (unsigned i = 0; i < 32 && x->kind == Syntax::name; ++i) {
        auto p = forms.find(x->text);
        if (p == forms.end())
            break;
        x = p->second;
    }
    return x;
}
bool flag_literal(const E& x) {
    return x->text == "true" || x->text == "false";
}
std::vector<std::string> consumption(const E& pattern, const Aliases& forms) {
    if (pattern && pattern->kind == Syntax::form_parameter)
        return {"form"};
    if (!pattern || !calls(pattern, "∷"))
        return {"whole"};
    std::vector<std::string> amounts{"cell"};
    auto t = expand(pattern->args[2], forms);
    if (t->kind == Syntax::bracket)
        for (size_t i = 0; i < t->labels.size(); ++i) {
            auto& e = t->args[i + 1];
            amounts.push_back(t->labels[i].empty() && e->kind == Syntax::name ? e->text : t->labels[i]);
        }
    return amounts;
}
bool overlap(E a, E b, const Aliases& forms, bool type = false, size_t depth = 0) {
    if (!a || !b)
        return !a && !b;
    if (depth > 64)
        fail(a->at, "pattern nesting is too deep");
    if (type) {
        a = expand(a, forms);
        b = expand(b, forms);
        if (a->kind == Syntax::wildcard || b->kind == Syntax::wildcard)
            return true;
        if (calls(a, "∪"))
            return overlap(a->args[1], b, forms, true, depth + 1) ||
                   overlap(a->args[2], b, forms, true, depth + 1);
        if (calls(b, "∪"))
            return overlap(a, b->args[1], forms, true, depth + 1) ||
                   overlap(a, b->args[2], forms, true, depth + 1);
    } else {
        if (a->kind == Syntax::form_parameter && b->kind == Syntax::form_parameter)
            return true;
        if ((a->kind == Syntax::name && !flag_literal(a)) || (b->kind == Syntax::name && !flag_literal(b)))
            return true;
        if (calls(a, "∷") && calls(b, "∷"))
            return overlap(a->args[2], b->args[2], forms, true, depth + 1);
    }
    if (a->kind != b->kind)
        return false;
    if (a->kind == Syntax::record) {
        if (a->labels.size() != b->labels.size())
            return false;
        for (size_t i = 0; i < a->labels.size(); ++i) {
            auto pos = std::find(b->labels.begin(), b->labels.end(), a->labels[i]);
            if (pos == b->labels.end() ||
                !overlap(a->args[i], b->args[pos - b->labels.begin()], forms, type, depth + 1))
                return false;
        }
        return true;
    }
    if (type && a->kind == Syntax::bracket) {
        if (a->labels.size() != b->labels.size())
            return false;
        for (size_t i = 1; i < a->args.size(); ++i) {
            auto x = a->args[i], y = b->args[i];
            if (x->kind == Syntax::number && y->kind == Syntax::number && x->text != y->text)
                return false;
        }
        return overlap(a->args.front(), b->args.front(), forms, true, depth + 1);
    }
    return render(a) == render(b);
}
} // namespace
void validate_statements(const Block& block, bool top) {
    std::map<std::string, std::vector<const Stmt*>> definitions;
    Aliases forms;
    for (auto& s : block) {
        if (s.kind == Statement::test && !top)
            fail(s.at, "test inside a body");
        if (s.kind == Statement::guard && top)
            fail(s.at, "guard outside an equation");
        if (s.kind == Statement::equation || (s.kind == Statement::definition && s.name != "_")) {
            auto& previous = definitions[s.name];
            for (auto p : previous) {
                if (p->kind != Statement::equation || s.kind != Statement::equation)
                    fail(s.at, "duplicate binding " + s.name + ", first bound at " + p->at.location());
                if (s.shared != p->shared)
                    fail(s.at, "inconsistent visibility for " + s.name);
                if (bool(s.left) != bool(p->left))
                    continue;
                if (s.effect != p->effect)
                    fail(s.at, "inconsistent request declarations for " + s.name);
                if (p->right->kind == Syntax::residual)
                    fail(s.at, "a residual equation must be last");
                if (consumption(s.left, forms) != consumption(p->left, forms) ||
                    consumption(s.right, forms) != consumption(p->right, forms))
                    fail(s.at, "inconsistent cell axes for " + s.name + ", first at " + p->at.location());
                if (s.right->kind != Syntax::residual && overlap(s.left, p->left, forms) &&
                    overlap(s.right, p->right, forms))
                    fail(s.at, "overlapping equations for " + s.name + ", first at " + p->at.location());
            }
            previous.push_back(&s);
            if (s.kind == Statement::definition && !s.value->verb)
                forms.emplace(s.name, s.value);
        }
        if (!s.body.empty())
            validate_statements(s.body, false);
    }
}
void check_arguments(const Stmt& decl, const Binding& a, const Binding& b, const Span& at) {
    if (bool(a) != bool(decl.left))
        fail(at, "wrong number of arguments for " + decl.name);
    Constraints vars;
    auto check = [&](const E& p, const Binding& x) {
        if (p && p->kind == Syntax::form_parameter && !x.form && !x.type.empty() && x.type != "·")
            fail(at, "expected a form argument for " + decl.name);
        if (!p || !calls(p, "∷"))
            return;
        auto spec = p->args[2];
        const bool array = spec->kind == Syntax::bracket;
        auto name = qualified_name(array ? spec->args[0] : spec);
        if (!x.type.empty() && !name.empty() && name != x.type && name != "·" && x.type != "·") {
            if (name == "i32" || name == "f32" || name == "f64" || name == "ℤ" || name == "ℚ" ||
                name == "text" || name == "flag")
                fail(at, "expected " + name + " for " + decl.name + ", got " + x.type);
        }
        if (!x.shape)
            return;
        if (decl.effect && x.shape->size() != (array ? spec->labels.size() : 0))
            fail(at, "requests cannot lift over a frame");
        if (!array)
            return;
        try {
            if (x.shape->size() < spec->labels.size())
                fail(at, "insufficient rank for " + decl.name);
            for (size_t i = 0; i < spec->labels.size(); ++i) {
                auto axis = spec->labels[i];
                auto extent = spec->args[i + 1];
                bool bare = axis.empty() && extent->kind == Syntax::name;
                if (bare)
                    axis = extent->text;
                auto j =
                    axis.empty() ? x.shape->size() - spec->labels.size() + i : axis_index(*x.shape, axis);
                Axis pat{axis, unknown, {}};
                if (!bare && extent->kind == Syntax::name)
                    pat.variable = extent->text;
                if (extent->kind == Syntax::number)
                    pat.length = std::stoull(extent->text);
                constrain((*x.shape)[j], pat, vars);
            }
        } catch (const std::exception& e) {
            fail(at, decl.name + " declared at " + decl.at.location() + "  " + e.what());
        }
    };
    check(decl.left, a);
    check(decl.right, b);
}
} // namespace hap::sem

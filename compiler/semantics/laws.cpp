#include "semantics/lower.hpp"

namespace hap::sem {
namespace {
bool same_input(const E& pattern, const E& input, bool request) {
    if (!pattern || !input)
        return !pattern && !input;
    if (pattern->kind == Syntax::form_parameter)
        return input->kind == Syntax::wildcard;
    if (request && input->text == "·" && pattern->kind == Syntax::name && pattern->text != "true" &&
        pattern->text != "false")
        return true;
    return calls(pattern, "∷") && render(pattern->args[2]) == render(input);
}
void variables(const E& x, std::set<std::string>& names) {
    if (!x)
        return;
    if (x->kind == Syntax::bracket) {
        for (size_t i = 0; i < x->labels.size(); ++i)
            if (!x->labels[i].empty() && x->args[i + 1]->kind == Syntax::name)
                names.insert(x->args[i + 1]->text);
    }
    for (const auto& a : x->args)
        variables(a, names);
}
} // namespace

Laws check_laws(const Block& block) {
    Laws out;
    for (const auto& law : block)
        if (law.kind == Statement::law) {
            if (law.left->kind != Syntax::call)
                fail(law.at, "a form law needs an algorithm on its left");
            const auto& call = law.left->args;
            const auto name = qualified_name(call[0]);
            bool found = false;
            for (const auto& s : block) {
                if (s.kind != Statement::equation || name != s.name)
                    continue;
                if (!same_input(s.left, call[1], law.effect) || !same_input(s.right, call[2], law.effect))
                    continue;
                if (s.effect != law.effect)
                    fail(law.at, s.effect ? "a request reply law must begin with ⎕"
                                          : "a pure equation cannot have a request reply law");
                if (!out.emplace(&s, &law).second)
                    fail(law.at, "duplicate law for " + name);
                found = true;
            }
            if (!found)
                fail(law.at, "no equation for law " + name + " with matching declared cell forms");
            std::set<std::string> input, output;
            variables(call[1], input);
            variables(call[2], input);
            variables(law.value, output);
            for (const auto& var : output)
                if (!input.contains(var))
                    fail(law.at, "unbound result extent " + var + " in law for " + name);
        }
    return out;
}

void check_result(const Stmt& law, const Binding& expected, const Binding& actual, const Span& at) {
    auto mismatch = [&](const std::string& reason) {
        fail(at, "result violates law for " + qualified_name(law.left->args[0]) + "  " + reason);
    };
    if (law.effect && actual.form)
        mismatch("a request reply must be concrete");
    if (!actual.type.empty() && actual.type != "·" && !expected.type.empty() && expected.type != "·" &&
        expected.type != actual.type)
        mismatch("expected " + expected.type + ", got " + actual.type);
    // Dynamic calls, including a supplied pricing policy, are checked at
    // the native return boundary. No inferred fact is invented for them.
    if (!actual.shape || !expected.shape)
        return;
    const auto& shape = *actual.shape;
    const auto& target = *expected.shape;
    if (shape.size() != target.size())
        mismatch("expected rank " + std::to_string(target.size()));
    for (size_t i = 0; i < target.size(); ++i) {
        const auto& a = shape[i];
        const auto& b = target[i];
        if (a.name != b.name || (b.length != unknown && a.length != b.length) ||
            (!b.variable.empty() && a.variable != b.variable))
            mismatch("expected axes " + describe(target) + ", got " + describe(shape));
    }
}
} // namespace hap::sem

#pragma once

#include "transform/float_words.hpp"
#include <array>

namespace hap::transform::floating {
// A two-term contraction with one unit coefficient has exactly the
// rounding points of a fused multiply-add. The rule depends on the
// mathematical expression, including the width of the coefficient.
inline std::array<E, 3> multiply_add(const E& formula, std::string_view type) {
    auto pair = [](const E& e) { return e && e->kind == Syntax::strand && e->args.size() == 2; };
    if (!call(formula, "∑", true) || !pair(formula->args[1]) || !pair(formula->args[2]))
        throw Unsupported{};
    auto& x = formula->args[1]->args;
    auto& y = formula->args[2]->args;
    auto unit = [&](const E& e) {
        return e->kind == Syntax::number && e->text == (type == "f32" ? "1f32" : "1f64");
    };
    for (size_t i = 0; i < 2; ++i) {
        if (unit(x[i]))
            return {x[1 - i], y[1 - i], y[i]};
        if (unit(y[i]))
            return {x[1 - i], y[1 - i], x[i]};
    }
    throw Unsupported{};
}

// A literal record in a typed map consists of actual scalar expressions.
// Resolve a record helper through its declaration. Only reduce guards
// whose truth follows from these scalar types. An unknown predicate or
// a missing field invalidates the proof, even in one arm of a conjunction.
class RecordFormula {
    std::string_view argument, type;
    const E& record;
    size_t index(const E& e) const {
        if (e->kind != Syntax::field || e->args[0]->kind != Syntax::name || e->args[0]->text != argument)
            throw Unsupported{};
        for (size_t j = 0; j < record->labels.size(); ++j)
            if (record->labels[j] == e->text)
                return j;
        throw Unsupported{};
    }
    // An empty description denotes an actual scalar, never a form.
    std::string_view description(const E& e) const {
        if (e->kind == Syntax::name && (e->text == "f32" || e->text == "f64"))
            return e->text;
        if (call(e, "∷", false)) {
            (void)index(e->args[2]);
            return type;
        }
        (void)index(e);
        return {};
    }
    bool known(const E& q) const {
        if (call(q, "¬", false))
            return !known(q->args[2]);
        if (call(q, "∧", true) || call(q, "∨", true)) {
            const bool x = known(q->args[1]), y = known(q->args[2]);
            return q->args[0]->text == "∧" ? x && y : x || y;
        }
        if (call(q, "≡", true)) {
            auto a = description(q->args[1]), b = description(q->args[2]);
            if (!a.empty() || !b.empty())
                return a == b;
        }
        throw Unsupported{};
    }
    const E& select(const Stmt& s) const {
        if (s.value && s.body.empty())
            return s.value;
        for (auto& step : s.body) {
            if (step.kind == Statement::guard) {
                if (known(step.left))
                    return step.value;
            } else if (step.kind == Statement::result && &step == &s.body.back())
                return step.value;
            else
                throw Unsupported{};
        }
        throw Unsupported{};
    }

  public:
    RecordFormula(const E& fields, std::string_view form) : type(form), record(fields) {}
    std::array<E, 3> prove(const Stmt* s) {
        if (!s || s->kind != Statement::equation || s->effect || s->left || !s->right ||
            s->right->kind != Syntax::name || s->right->text == "_" || record->kind != Syntax::record ||
            record->labels.size() != 3)
            throw Unsupported{};
        argument = s->right->text;
        auto terms = multiply_add(select(*s), type);
        unsigned used = 0;
        for (auto& term : terms) {
            auto pos = index(term);
            used |= 1u << pos;
            term = record->args[pos];
        }
        if (used != 7)
            throw Unsupported{};
        return terms;
    }
};
} // namespace hap::transform::floating

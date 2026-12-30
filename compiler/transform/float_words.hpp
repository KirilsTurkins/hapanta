#pragma once

#include "common/literal.hpp"
#include "transform/kernel.hpp"
#include <bit>
#include <charconv>

// A typed scalar may inspect the encoding of its own floating cells. Keep
// the unsigned representation in the same vector register. Only admit
// operations for which every lane, including a skipped guard, is total.
namespace hap::transform::floating {
struct Unsupported {};

struct Cell {
    unsigned id = 0;
    // The union of the bits that may be set. No mask denotes a real cell.
    std::optional<uint64_t> possible;
    Cell() = default;
    Cell(unsigned value) : id(value) {}
    Cell(unsigned value, uint64_t bits) : id(value), possible(bits) {}
};
using Scope = std::map<std::string, Cell, std::less<>>;

inline bool call(const E& n, std::string_view op, bool dyad) {
    return n && n->kind == Syntax::call && n->args[0]->kind == Syntax::primitive && n->args[0]->text == op &&
           bool(n->args[1]) == dyad;
}
inline bool typed(const E& n, std::string_view op, std::string_view form) {
    return call(n, op, true) && n->args[1]->kind == Syntax::name && n->args[1]->text == form;
}
inline bool decode(const E& n, std::string_view form) {
    return typed(n, "⊥", form) && call(n->args[2], "⊤", false);
}

template <class Graph> struct Words {
    Graph& g;
    const Scope& scope;
    std::string_view form() const {
        return g.form == "f32" ? "u32" : "u64";
    }
    uint64_t all() const {
        return g.form == "f32" ? UINT32_MAX : UINT64_MAX;
    }
    static Number literal(const E& n) {
        try {
            return number(n->text);
        } catch (const std::invalid_argument& e) {
            fail(n->at, e.what());
        }
    }

    bool recognizes(const E& n) const {
        if (n->kind == Syntax::name) {
            auto pos = scope.find(n->text);
            return pos != scope.end() && pos->second.possible;
        }
        if (n->kind == Syntax::number)
            return literal(n).form == form();
        if (n->kind == Syntax::field)
            return n->text == "packed" && typed(n->args[0], "⍕", form());
        if (n->kind != Syntax::call)
            return false;
        const auto& verb = n->args[0];
        return decode(n, form()) || (verb->kind == Syntax::modifier && verb->text == "∵") ||
               (call(n, "×", true) && (recognizes(n->args[1]) || recognizes(n->args[2])));
    }

    // Repacking the floor of a nonnegative exact quotient by 2^s
    // always succeeds. The exact divide and the intermediate box vanish.
    Cell quotient(const E& n) {
        const auto& round = n->args[0]->args[2];
        if (!call(round, "⌊", false))
            throw Unsupported{};
        const auto& div = round->args[2];
        if (!call(div, "÷", true) || !call(div->args[1], "⊥", false) || div->args[2]->kind != Syntax::number)
            throw Unsupported{};
        const auto& text = div->args[2]->text;
        uint64_t divisor;
        auto [p, ec] = std::from_chars(text.data(), text.data() + text.size(), divisor);
        if (ec != std::errc{} || p != text.data() + text.size() || !std::has_single_bit(divisor) ||
            divisor > all())
            throw Unsupported{};
        auto cell = word(div->args[1]->args[2]);
        if (divisor == 1)
            return cell;
        auto shift = unsigned(std::countr_zero(divisor));
        return {g.push({ir::Op::shift_right, cell.id, 0, shift}), *cell.possible >> shift};
    }
    Cell multiply(const E& n) {
        auto a = n->args[1], b = n->args[2];
        if (a->kind != Syntax::number)
            std::swap(a, b);
        if (a->kind != Syntax::number)
            throw Unsupported{};
        const auto factor = literal(a);
        if (factor.form != form() || !std::has_single_bit(factor.bits))
            throw Unsupported{};
        auto cell = word(b);
        if (factor.bits == 1)
            return cell;
        auto shift = unsigned(std::countr_zero(factor.bits));
        if (*cell.possible > (all() >> shift))
            throw Unsupported{};
        return {g.push({ir::Op::shift_left, cell.id, 0, shift}), *cell.possible << shift};
    }
    Cell word(const E& n) {
        if (!recognizes(n))
            throw Unsupported{};
        if (n->kind == Syntax::name)
            return scope.at(n->text);
        if (n->kind == Syntax::number) {
            const auto v = literal(n);
            return {g.push({ir::Op::literal, 0, 0, v.bits}), v.bits};
        }
        if (n->kind == Syntax::field)
            return quotient(n);
        if (decode(n, form()))
            return {g.expression(n->args[2]->args[2], scope), all()};
        if (call(n, "×", true))
            return multiply(n);
        const auto& verb = n->args[0]->args[0];
        if (!n->args[1] || verb->kind != Syntax::primitive)
            throw Unsupported{};
        auto a = word(n->args[1]), b = word(n->args[2]);
        if (verb->text == "∧")
            return {g.push({ir::Op::mask_and, a.id, b.id}), *a.possible & *b.possible};
        if (verb->text == "∨")
            return {g.push({ir::Op::merge_bits, a.id, b.id}), *a.possible | *b.possible};
        throw Unsupported{};
    }
};
} // namespace hap::transform::floating

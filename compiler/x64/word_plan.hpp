#pragma once

#include "ir/recurrence.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <stdexcept>

namespace hap::x64::words {
using S = ir::StepOp;
enum class V { left, right, literal, add, sub, band, bandnot, bor, bxor, equal, greater, blend };
struct Node {
    V op{};
    unsigned a{}, b{}, c{};
    uint64_t bits{};
    auto operator<=>(const Node&) const = default;
};
struct Lane {
    Node op;
    unsigned reg{};
    bool hoisted = false;
};

// One lane per scalar throughout the expression. Flags are full-width
// masks until the store. A checked operation reports overflow only for
// lanes that actually reached that arm of the source equation.
struct Plan {
    unsigned width, result{}, fault{}, live{}, cost{}, scratch{};
    const uint64_t full, high;
    std::vector<Lane> code{{}};
    std::map<Node, unsigned> known;
    unsigned zero, ones, sign;
    explicit Plan(unsigned size) : width(size), full(UINT64_MAX >> (64 - 8 * size)), high((full >> 1) + 1) {
        zero = literal(0);
        ones = literal(full);
        sign = literal(high);
    }
    unsigned put(Node node) {
        auto [it, fresh] = known.emplace(node, unsigned(code.size()));
        if (fresh)
            code.push_back({node});
        return it->second;
    }
    unsigned literal(uint64_t bits) {
        return put({V::literal, 0, 0, 0, bits & full});
    }
    bool constant(unsigned id) const {
        return code[id].op.op == V::literal;
    }
    uint64_t value(unsigned id) const {
        return code[id].op.bits;
    }
    uint64_t apply(V op, uint64_t a, uint64_t b) const {
        switch (op) {
        case V::add:
            return (a + b) & full;
        case V::sub:
            return (a - b) & full;
        case V::band:
            return a & b;
        case V::bandnot:
            return (~a) & b;
        case V::bor:
            return a | b;
        case V::bxor:
            return a ^ b;
        case V::equal:
            return a == b ? full : 0;
        case V::greater:
            return (a ^ high) > (b ^ high) ? full : 0;
        default:
            throw std::logic_error("invalid word operation");
        }
    }
    // Evaluate a lane under a single equality. An unknown value stays
    // unknown unless the other operand alone determines the result.
    std::optional<uint64_t> when(unsigned id, unsigned term, uint64_t bits) const {
        std::vector<std::optional<uint64_t>> values(id + 1);
        for (auto i = 1u; i <= id; ++i) {
            const auto& op = code[i].op;
            const auto a = values[op.a], b = values[op.b];
            auto& out = values[i];
            if (i == term)
                out = bits;
            else if (op.op == V::literal)
                out = op.bits;
            else if (op.op == V::blend) {
                if (auto mask = values[op.c])
                    out = *mask ? b : a;
                else if (a == b)
                    out = a;
            } else if (a && b)
                out = apply(op.op, *a, *b);
            else if ((op.op == V::band && (a == 0 || b == 0)) ||
                     (op.op == V::bandnot && (a == full || b == 0)))
                out = 0;
            else if (op.op == V::bor && (a == full || b == full))
                out = full;
        }
        return values[id];
    }
    bool nonnegative(unsigned id) const {
        auto op = code[id].op;
        if (op.op == V::literal)
            return !(op.bits & high);
        return op.op == V::band &&
               ((constant(op.a) && !(value(op.a) & high)) || (constant(op.b) && !(value(op.b) & high)));
    }
    unsigned binary(V op, unsigned a, unsigned b) {
        if (constant(a) && constant(b))
            return literal(apply(op, value(a), value(b)));
        if (op == V::equal || op == V::add || op == V::band || op == V::bxor || op == V::bor) {
            if (b < a)
                std::swap(a, b);
        }
        switch (op) {
        case V::add:
            if (a == zero || b == zero)
                return a == zero ? b : a;
            break;
        case V::sub:
            if (a == b)
                return zero;
            if (b == zero)
                return a;
            break;
        case V::equal:
            if (a == b)
                return ones;
            break;
        case V::greater:
            if (a == b)
                return zero;
            break;
        case V::band:
            if (a == zero || b == zero)
                return zero;
            if (a == ones || a == b)
                return b;
            if (b == ones)
                return a;
            break;
        case V::bandnot:
            if (b == zero || a == ones || a == b)
                return zero;
            if (a == zero)
                return b;
            break;
        case V::bor:
            if (a == ones || b == ones)
                return ones;
            if (a == b || a == zero)
                return b;
            if (b == zero)
                return a;
            break;
        case V::bxor:
            if (a == b)
                return zero;
            if (a == zero)
                return b;
            if (b == zero)
                return a;
            break;
        default:
            break;
        }
        return put({op, a, b});
    }
    unsigned invert(unsigned id) {
        return binary(V::bxor, id, ones);
    }
    unsigned greater(unsigned a, unsigned b, bool is_signed) {
        if (!is_signed) {
            if (b == ones || a == zero)
                return zero;
            if (b == zero)
                return invert(binary(V::equal, a, zero));
            if (!nonnegative(a) || !nonnegative(b)) {
                a = binary(V::bxor, a, sign);
                b = binary(V::bxor, b, sign);
            }
        }
        return binary(V::greater, a, b);
    }
    unsigned blend(unsigned a, unsigned b, unsigned mask) {
        if (a == b || mask == zero)
            return a;
        if (mask == ones)
            return b;
        const auto first = code[a].op;
        if (first.op == V::blend && first.c == mask)
            a = first.a;
        const auto test = code[mask].op;
        if (test.op == V::equal && (constant(test.a) || constant(test.b))) {
            const auto term = constant(test.a) ? test.b : test.a;
            const auto bits = value(constant(test.a) ? test.a : test.b);
            auto earlier = when(b, term, bits);
            if (earlier && when(a, term, bits) == earlier)
                return a;
        }
        if (a == zero)
            return binary(V::band, mask, b);
        if (b == zero)
            return binary(V::bandnot, mask, a);
        return put({V::blend, a, b, mask});
    }
    unsigned checked(bool add, unsigned a, unsigned b, bool is_signed, unsigned active) {
        const auto z = binary(add ? V::add : V::sub, a, b);
        unsigned bad;
        if (constant(b) && value(b) == 1) {
            const auto upper = is_signed ? high - 1 : full;
            const auto limit = add ? upper : is_signed ? high : 0;
            if (!constant(a) && when(active, a, limit) == 0)
                return z;
            bad = binary(V::equal, a, literal(limit));
        } else if (!is_signed) {
            bad = add ? greater(a, z, false) : greater(b, a, false);
        } else {
            // A signed sum changes both signs on overflow. A difference
            // overflows if the operands differ in sign and the result
            // differs in sign from the minuend.
            auto first = binary(V::bxor, a, z);
            auto second = add ? binary(V::bxor, b, z) : binary(V::bxor, a, b);
            bad = greater(zero, binary(V::band, first, second), true);
        }
        fault = binary(V::bor, fault, binary(V::band, active, bad));
        return z;
    }
    bool lower(const ir::Recurrence& k, std::optional<V> fixed) {
        if (k.shape.state != Scalar::none && word_width(k.shape.state) != width)
            return false;
        if (word_width(k.shape.output) != width && k.shape.output != Scalar::flag &&
            k.shape.output != Scalar::label)
            return false;
        std::vector<std::pair<unsigned, unsigned>> guards;
        unsigned active = ones, after = 0, condition = 0;
        fault = zero;
        std::vector<unsigned> defs(k.code.size());
        for (size_t i = 0; i < k.code.size(); ++i) {
            const auto& step = k.code[i];
            if (step.type != Scalar::none && step.type != Scalar::flag && step.type != Scalar::label &&
                word_width(step.type) != width)
                return false;
            const auto a = defs[step.a], b = defs[step.b];
            const bool sign_order = signed_scalar(k.code[step.a].type);
            auto& out = defs[i];
            switch (step.op) {
            case S::state:
            case S::input:
                if (step.type == Scalar::none)
                    break;
                if ((step.op == S::state && fixed == V::left) || (step.op == S::input && fixed == V::right)) {
                    out = zero;
                    break;
                }
                out = put({step.op == S::state ? V::left : V::right});
                if (step.type == Scalar::flag)
                    out = binary(V::sub, zero, out);
                break;
            case S::literal:
                out = step.type == Scalar::flag && step.bits ? ones : literal(step.bits);
                break;
            case S::mask: // vector flags are already full masks
            case S::retype:
            case S::promote:
                out = a;
                break;
            case S::band:
                out = binary(V::band, a, b);
                break;
            case S::bor:
                out = binary(V::bor, a, b);
                break;
            case S::bxor:
                out = binary(V::bxor, a, b);
                break;
            case S::invert:
                out = invert(a);
                break;
            case S::add:
            case S::sub:
                out = checked(step.op == S::add, a, b, sign_order, active);
                break;
            case S::negate:
                out = checked(false, zero, a, sign_order, active);
                break;
            case S::minimum:
                out = blend(a, b, greater(a, b, sign_order));
                break;
            case S::maximum:
                out = blend(a, b, greater(b, a, sign_order));
                break;
            case S::equal:
                out = binary(V::equal, a, b);
                break;
            case S::ne:
                out = invert(binary(V::equal, a, b));
                break;
            case S::lt:
                out = greater(b, a, sign_order);
                break;
            case S::gt:
                out = greater(a, b, sign_order);
                break;
            case S::le:
                out = invert(greater(a, b, sign_order));
                break;
            case S::ge:
                out = invert(greater(b, a, sign_order));
                break;
            case S::skip:
                condition = a;
                after = binary(V::bandnot, a, active);
                active = binary(V::band, active, a);
                break;
            case S::yield:
                if (condition) {
                    if (active != zero)
                        guards.emplace_back(condition, a);
                    active = after;
                    condition = 0;
                } else
                    result = a;
                break;
            default:
                return false;
            }
        }
        // Guard priority is independent of the masks used for faults.
        // Overwrite in reverse order so the first matching arm wins.
        for (auto it = guards.rbegin(); it != guards.rend(); ++it)
            result = blend(result, it->second, it->first);
        if (k.shape.output == Scalar::flag)
            result = binary(V::band, result, literal(1));
        if (fault == zero)
            fault = 0;
        return true;
    }
    bool schedule(bool hoist) {
        const auto n = unsigned(code.size());
        std::vector<unsigned> last(n);
        last[result] = n;
        last[fault] = n;
        for (auto i = n - 1; i; --i)
            if (last[i]) {
                auto& op = code[i].op;
                for (auto id : {op.a, op.b, op.c})
                    if (id && !last[id])
                        last[id] = i;
            }
        live = 0;
        std::array<unsigned, 16> ends{};
        for (unsigned i = 1; i < n; ++i) {
            auto& lane = code[i];
            lane.hoisted = false;
            if (!last[i])
                continue;
            if (hoist && constant(i)) {
                if (live == ends.size())
                    return false;
                ends[live] = n;
                lane.hoisted = true;
                lane.reg = live++;
            }
        }
        for (unsigned i = 1; i < n; ++i) {
            auto& lane = code[i];
            if (!last[i]) {
                lane.reg = 16;
                continue;
            }
            if (lane.hoisted)
                continue;
            unsigned reg = 0;
            while (reg < ends.size() && ends[reg] > i)
                ++reg;
            if (reg == ends.size())
                return false;
            ends[reg] = last[i];
            lane.reg = reg;
            live = std::max(live, reg + 1);
        }
        return true;
    }
    bool prepare(const ir::Recurrence& k, std::optional<V> fixed = {}) {
        if (!lower(k, fixed))
            return false;
        for (auto hoist : {true, false}) {
            if (!schedule(hoist))
                continue;
            scratch = cost = 0;
            for (size_t i = 1; i < code.size(); ++i) {
                auto& item = code[i];
                if (item.hoisted)
                    ++scratch;
                else if (item.reg != 16)
                    ++cost;
            }
            if (width != word_width(k.shape.output))
                live = std::max(live, scratch + 2);
            if (live <= 16)
                return true;
        }
        return false;
    }
};
} // namespace hap::x64::words

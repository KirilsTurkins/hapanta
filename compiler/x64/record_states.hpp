#pragma once

#include "ir/recurrence.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace hap::x64::detail {
namespace record_states {
using S = ir::StepOp;

constexpr unsigned node(unsigned field) {
    return field ? field + 1 : 0;
}

// Only fold arithmetic in the small unsigned domain. A result outside
// that domain keeps its checked instruction, even if a subsequent
// Boolean identity discards the result.
inline std::optional<unsigned> evaluate(S op, unsigned x, unsigned y, bool flag) {
    switch (op) {
    case S::invert:
        return x ^ (flag ? 1u : 255u);
    case S::negate:
        return 0u - x;
    case S::add:
        return x + y;
    case S::sub:
        return x - y;
    case S::mul:
        return x * y;
    case S::minimum:
        return std::min(x, y);
    case S::maximum:
        return std::max(x, y);
    case S::band:
        return x & y;
    case S::bor:
        return x | y;
    case S::bxor:
        return x ^ y;
    case S::equal:
        return x == y;
    case S::ne:
        return x != y;
    case S::lt:
        return x < y;
    case S::le:
        return x <= y;
    case S::gt:
        return x > y;
    case S::ge:
        return x >= y;
    default:
        return {};
    }
}

inline unsigned simplify(std::vector<ir::Step>& code, ir::Step s) {
    const auto& a = code[s.a];
    const auto& b = code[s.b];
    if (a.type == Scalar::flag && s.op >= S::band && s.op <= S::bor &&
        (a.op == S::literal || b.op == S::literal)) {
        const auto x = a.op == S::literal ? s.a : s.b;
        const auto y = a.op == S::literal ? s.b : s.a;
        return (code[x].bits != 0) == (s.op == S::bor) ? x : y;
    }
    if ((a.type == Scalar::flag || a.type == Scalar::u8) && a.op == S::literal &&
        (!ir::step_binary(s.op) || b.op == S::literal)) {
        auto v = evaluate(s.op, unsigned(a.bits), unsigned(b.bits), a.type == Scalar::flag);
        if (v && *v <= (s.type == Scalar::flag ? 1u : 255u))
            s = {S::literal, s.type, 0, 0, *v};
    }
    auto id = unsigned(code.size());
    code.push_back(s);
    return id;
}

// A discarded guard may have an eager, faulting operand. Keep every
// reachable arithmetic check in its original position. A skipped
// return arm, in contrast, is never evaluated by the language.
inline void prune(std::vector<ir::Step>& code) {
    std::vector<bool> live(code.size(), true);
    for (unsigned i = 0; i < code.size(); ++i) {
        const auto op = code[i].op;
        live[i] = op == S::state || op == S::input || op >= S::assign || (op >= S::negate && op <= S::mul);
    }
    for (size_t i = code.size(); i--;) {
        const auto& s = code[i];
        if (!live[i] || s.op <= S::literal)
            continue;
        live[s.a] = true;
        if (ir::step_binary(s.op))
            live[s.b] = true;
    }
    std::vector<unsigned> positions(code.size());
    unsigned next = 0;
    for (size_t i = 0; i < code.size(); ++i) {
        positions[i] = next;
        next += unsigned(live[i]);
    }
    for (size_t i = 0; i < code.size(); ++i) {
        if (!live[i])
            continue;
        auto s = code[i];
        s.a = positions[s.a];
        if (ir::step_binary(s.op) || s.op == S::skip)
            s.b = positions[s.b];
        code[positions[i]] = s;
    }
    code.resize(next);
}

inline ir::Recurrence specialize(const ir::Recurrence& source, unsigned field, unsigned value) {
    auto part = source;
    auto& code = part.code;
    const auto first = unsigned(source.fields.size() + 1);
    code.resize(first);
    std::vector<unsigned> ids(source.code.size());
    for (unsigned i = 0; i < first; ++i)
        ids[i] = i;
    ids[node(field)] = first;
    code.push_back({S::literal, source.fields[field].type, 0, 0, value});
    unsigned guard = 0;
    for (unsigned i = first; i < source.code.size(); ++i) {
        auto s = source.code[i];
        if (s.op != S::literal && s.op != S::yield)
            s.a = ids[s.a];
        if (ir::step_binary(s.op))
            s.b = ids[s.b];
        if (ir::step_value(s.op)) {
            ids[i] = simplify(code, s);
            continue;
        }
        if (s.op == S::skip) {
            if (code[s.a].op == S::literal) {
                if (!code[s.a].bits)
                    i = s.b - 1;
                continue;
            }
            guard = unsigned(code.size());
        }
        ids[i] = unsigned(code.size());
        code.push_back(s);
        if (s.op == S::yield) {
            if (!guard)
                break;
            code[guard].b = unsigned(code.size());
            guard = 0;
        }
    }
    prune(code);
    return part;
}

struct Variant {
    unsigned value;
    ir::Recurrence body;
};

struct Dispatch {
    unsigned field = max_state_fields;
    std::vector<Variant> cases;
};

// Choose the most frequently tested state byte. Seed the work list
// from comparisons and assigned literals, then follow computed
// successors. The unspecialized body covers every other state.
inline Dispatch plan(const ir::Recurrence& k) {
    unsigned field = 0, best = 0;
    if (k.code.size() < 18)
        return {};
    for (unsigned i = 0; i < k.fields.size(); ++i) {
        if (scalar_width(k.fields[i].type) != 1 || signed_scalar(k.fields[i].type))
            continue;
        unsigned score = 0;
        for (auto s : k.code) {
            if (ir::step_condition(s.op) && (s.a == node(i) || s.b == node(i)))
                ++score;
            if (s.op == S::skip && s.a == node(i))
                ++score;
        }
        if (score > best) {
            field = i;
            best = score;
        }
    }
    if (best < 2)
        return {};
    std::array<bool, 256> seen{};
    std::vector<unsigned> pending;
    auto enqueue = [&](const ir::Step& s) {
        if (s.op == S::literal && s.bits < seen.size() && !seen[size_t(s.bits)]) {
            pending.push_back(unsigned(s.bits));
            seen[size_t(s.bits)] = true;
        }
    };
    auto assigned = [&](const ir::Recurrence& r) {
        for (auto s : r.code)
            if (s.op == S::assign && s.b == field)
                enqueue(r.code[s.a]);
    };
    enqueue({S::literal, k.fields[field].type});
    if (k.fields[field].type == Scalar::flag)
        enqueue({S::literal, Scalar::flag, 0, 0, 1});
    assigned(k);
    for (auto s : k.code)
        if (ir::step_condition(s.op)) {
            if (s.a == node(field))
                enqueue(k.code[s.b]);
            if (s.b == node(field))
                enqueue(k.code[s.a]);
        }
    Dispatch result{field, {}};
    size_t budget = k.code.size() * 3;
    for (unsigned i = 0; i < pending.size() && i < 16; ++i) {
        auto body = specialize(k, field, pending[i]);
        if (body.code.size() * 4 >= k.code.size() * 3 || body.code.size() > budget || !body.valid())
            continue;
        assigned(body);
        budget -= body.code.size();
        result.cases.push_back({pending[i], std::move(body)});
    }
    return result;
}
} // namespace record_states
} // namespace hap::x64::detail

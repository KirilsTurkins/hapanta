#include "gpu/program.hpp"

#include <array>

namespace hap::gpu {
namespace {
// a[0]*x0 + ... + a[n-1]*x[n-1] + b. Accumulate in the ring of
// 32-bit words. Both the original and the replacement independently
// prove that every intermediate is representable on the admitted
// domain. Two congruent outputs in that range are the same integer.
struct Linear {
    std::array<uint32_t, device::max_inputs> a{};
    uint32_t b{};
};
std::optional<Linear> linear(const Map& map) {
    std::array<Linear, first_result + max_steps> expressions{};
    for (Value i = 0; i < map.arity; ++i)
        expressions[i].a[i] = 1;
    auto next = first_result;
    for (auto s : map.steps) {
        const auto& x = expressions[s.source];
        auto& dst = expressions[next++];
        if (s.op == Op::multiply && s.other == constant) {
            for (Value i = 0; i < map.arity; ++i)
                dst.a[i] = x.a[i] * s.immediate;
            dst.b = x.b * s.immediate;
        } else if (s.op == Op::add || s.op == Op::reverse_subtract) {
            const auto y = s.other == constant ? Linear{{}, s.immediate} : expressions[s.other];
            const bool sub = s.op == Op::reverse_subtract;
            for (Value i = 0; i < map.arity; ++i)
                dst.a[i] = sub ? y.a[i] - x.a[i] : y.a[i] + x.a[i];
            dst.b = sub ? y.b - x.b : y.b + x.b;
        } else
            return {};
    }
    return expressions[next - 1];
}

unsigned cost(const Map& map) {
    unsigned cycles = 0;
    for (auto step : map.steps)
        cycles += step.op == Op::multiply ? 3 : 1;
    return cycles;
}
// A channel transformation moves four independent bytes. Each bit
// after any number of masks is either its input, its complement or a
// constant. Track those choices through the same permutations, then
// emit at most one shuffle and two masks. Keep a single operation for
// the identity so the result still has the original frame and cell.
uint32_t shuffle(uint32_t value, uint32_t selectors, unsigned width) {
    uint32_t result = 0;
    const auto mask = (1u << width) - 1;
    for (unsigned i = 0; i < 4; ++i) {
        const auto channel = (selectors >> (4 * i)) & 3u;
        result |= ((value >> (width * channel)) & mask) << (width * i);
    }
    return result;
}

Map channels(const Map& original) {
    if (original.arity != 1 || !valid(original))
        return original;
    constexpr uint32_t identity = 0x3210;
    uint32_t order = identity, keep = UINT32_MAX, flip = 0;
    Value source = right_input;
    for (size_t i = 0; i < original.steps.size(); ++i) {
        auto step = original.steps[i];
        if (step.source != source || step.other != constant)
            return original;
        source = static_cast<Value>(first_result + i);
        const auto bits = step.immediate;
        switch (step.op) {
        case Op::permute:
            order = shuffle(order, bits, 4);
            keep = shuffle(keep, bits, 8);
            flip = shuffle(flip, bits, 8);
            break;
        case Op::bit_xor:
            flip ^= bits;
            break;
        case Op::bit_and:
            keep &= bits;
            flip &= bits;
            break;
        case Op::bit_or:
            keep &= ~bits;
            flip |= bits;
            break;
        default:
            return original;
        }
    }

    Map candidate{Lane::rgba, {}};
    source = right_input;
    auto append = [&](Op op, uint32_t bits) {
        candidate.steps.push_back({op, source, constant, bits});
        source = static_cast<Value>(first_result + candidate.steps.size() - 1);
    };
    if (order != identity && keep)
        append(Op::permute, order);
    if (keep == ~flip && flip)
        append(Op::bit_or, flip);
    else {
        if (keep != UINT32_MAX)
            append(Op::bit_and, keep);
        if (flip || candidate.steps.empty())
            append(Op::bit_xor, flip);
    }
    if (candidate.steps.size() >= original.steps.size() || !valid(candidate))
        return original;
    return candidate;
}
} // namespace

Map simplify(const Map& original) {
    if (original.lane == Lane::rgba && original.steps.size() > 1)
        return channels(original);
    if (!signed_lane(original.lane) || original.steps.size() < 2)
        return original;
    const auto limit = input_limit(original);
    if (!limit)
        return original;
    auto sum = linear(original);
    if (!sum)
        return original;
    Map candidate{original.lane, {}, original.arity};
    auto append = [&](Step step) {
        candidate.steps.push_back(step);
        return static_cast<Value>(first_result + candidate.steps.size() - 1);
    };
    Value result = right_input;
    for (Value i = 0; i < candidate.arity; ++i) {
        const auto coeff = sum->a[i];
        // Never drop an argument. Shape and range checks still apply
        // even to terms that algebraically cancel.
        if (!coeff)
            return original;
        if (i && coeff == UINT32_MAX) {
            result = append({Op::reverse_subtract, i, result});
            continue;
        }
        Value term = i;
        if (coeff == 2)
            term = append({Op::add, i, i});
        else if (coeff == UINT32_MAX)
            term = append({Op::reverse_subtract, i});
        else if (coeff != 1)
            term = append({Op::multiply, i, constant, coeff});
        result = i ? append({Op::add, term, result}) : term;
    }
    if (sum->b)
        append({Op::add, result, constant, sum->b});
    if (candidate.steps.empty() || candidate.steps.size() >= original.steps.size() ||
        cost(candidate) >= cost(original) || input_limit(candidate).value_or(0) < *limit)
        return original;
    return candidate;
}
} // namespace hap::gpu

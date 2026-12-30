#include "x64/value_access.hpp"

#include <algorithm>
#include <bit>

namespace hap::x64::value_code {
namespace {
using namespace rt::transient;
using K = ir::Arg::Kind;
using Mode = Step::Mode;

struct Bound {
    ir::Id subject;
    Word endpoint;
    bool lower, strict;
};

struct Planner {
    Steps& steps;
    std::span<const size_t> definitions, regions;
    std::span<const unsigned> uses;

    Word constant(const ir::Arg& arg, size_t at) const {
        if (arg.kind == K::immediate)
            return arg.bits;
        if (arg.kind != K::value || definitions[arg.id()] >= at)
            return 0;
        const auto& literal = steps[definitions[arg.id()]];
        return literal.mode == Mode::constant ? literal.literal : 0;
    }
    // These unary queries return an exact nonnegative count or decline.
    // In particular, proving the representation of an arbitrary integer
    // would not prove its sign.
    const Step* count(ir::Id id, size_t at) const {
        const auto i = definitions[id];
        if (i >= at)
            return nullptr;
        const auto& step = steps[i];
        const auto& op = step.helper;
        if (step.mode != Mode::invoke || step.continuation ||
            (op != "hp_local_length" && op != "hp_local_field_count" && op != "hp_local_axis_count" &&
             op != "hp_local_shape_rank" && op != "hp_local_utf8_length"))
            return nullptr;
        return &step;
    }
    std::optional<Bound> bound(size_t at, bool outside) const {
        const auto& step = steps[at];
        const auto& op = step.helper;
        const bool positive = op == (outside ? "hp_local_equal" : "hp_local_ne");
        if (step.mode != Mode::invoke || step.continuation ||
            (!positive && op != "hp_local_ge" && op != "hp_local_gt" && op != "hp_local_le" &&
             op != "hp_local_lt"))
            return {};
        const auto a = constant(step.args[0], at), b = constant(step.args[1], at);
        if (bool(a) == bool(b))
            return {};
        const auto& input = step.args[a ? 1 : 0];
        if (input.kind != K::value)
            return {};
        if (positive) {
            // n ≠ 0 on the inside, or n = 0 on the outside, is exactly
            // the strict lower endpoint zero when n is a count.
            if ((a ? a : b) != number_word(0) || !count(input.id(), at))
                return {};
            return Bound{input.id(), number_word(0), true, true};
        }
        // Move the subject to the left. For disjunction use De Morgan's
        // law to find the closed interval whose complement is requested.
        const bool greater = op == "hp_local_ge" || op == "hp_local_gt";
        const bool strict = op == "hp_local_gt" || op == "hp_local_lt";
        return Bound{input.id(), a ? a : b, (greater != bool(a)) != outside, strict != outside};
    }
    void fold(size_t at) {
        auto& step = steps[at];
        const bool outside = step.helper == "hp_local_or";
        if ((!outside && step.helper != "hp_local_and") || step.mode != Mode::invoke || step.continuation)
            return;
        auto& x = step.args[0];
        auto& y = step.args[1];
        if (x.kind != K::value || y.kind != K::value || uses[x.id()] != 1 || uses[y.id()] != 1)
            return;
        const auto a = definitions[x.id()], b = definitions[y.id()];
        if (a >= at || b >= at || a == b || regions[a] != regions[at] || regions[b] != regions[at])
            return;
        auto first = bound(a, outside), last = bound(b, outside);
        if (!first || !last || first->lower == last->lower ||
            !same_integer_layout(first->endpoint, last->endpoint))
            return;
        // A repeated length of the very same array often separates
        // the comparisons. Keep the first read at its original site.
        auto subject = first->subject;
        size_t duplicate = steps.size();
        if (subject != last->subject) {
            auto later = last->subject;
            if (definitions[subject] > definitions[later])
                std::swap(subject, later);
            const auto* lhs = count(subject, at);
            const auto* rhs = count(later, at);
            if (!lhs || !rhs || lhs->helper != rhs->helper || lhs->args[1].kind != K::value ||
                rhs->args[1].kind != K::value || lhs->args[1].id() != rhs->args[1].id() || uses[later] != 1 ||
                regions[definitions[subject]] != regions[at] || regions[definitions[later]] != regions[at])
                return;
            duplicate = definitions[later];
        }
        if (!first->lower)
            std::swap(first, last);
        // Keep fault and request order. No other operation may have
        // observed or changed the state between the comparisons and use.
        for (auto k = std::min(a, b) + 1; k < at; ++k)
            if (k != a && k != b && k != duplicate && steps[k].mode != Mode::skip &&
                steps[k].mode != Mode::alias && steps[k].mode != Mode::constant)
                return;
        const auto lo = first->endpoint, hi = last->endpoint;
        const auto tag = static_cast<uint8_t>(lo & mask);
        const auto decode = tag == index_tag ? index_number : number_value;
        // Decoded words are at most 61 bits. Reject empty intervals
        // before closing an open endpoint at a representation limit.
        if (decode(lo) + first->strict > decode(hi) - last->strict)
            return;
        constexpr Word stride = mask + 1;
        const auto begin = lo + stride * first->strict;
        const auto end = hi - stride * last->strict;
        step.helper = outside ? "hp_local_outside" : "hp_local_within";
        step.args = {ir::Arg::value(subject), ir::Arg::imm(begin), ir::Arg::imm(end)};
        step.guarded = {Guarded::interval, 0, tag, static_cast<uint8_t>(outside ? 0x87 : 0x86)};
        for (auto index : {a, b, duplicate}) {
            if (index == steps.size())
                continue;
            steps[index] = Step{};
            steps[index].mode = Mode::skip;
        }
    }
};
} // namespace

void group_intervals(Steps& steps, std::span<const size_t> definitions, std::span<const size_t> regions,
                     std::span<const unsigned> uses) {
    Planner plan{steps, definitions, regions, uses};
    for (size_t i = 0; i < steps.size(); ++i)
        plan.fold(i);
}

// RCX is still the unmodified input on every miss. Both endpoints
// are constants and the slow path materializes them only on demand.
void Access::interval(const Step& step) {
    const auto first = step.args[1].bits, width = step.args[2].bits - first;
    std::vector<size_t> other;
    if (step.guarded.tag == index_tag) {
        emit({0x48, 0x85, 0xc9});                                // test rcx,rcx
        other.push_back(branch(first & wide_bit ? 0x89 : 0x88)); // jns or js
    }
    // Subtract in the encoded domain. Equal tags cancel, so the low
    // bits of the same difference test the input's representation.
    const auto bias = std::bit_cast<int64_t>(Word{0} - first);
    if (bias >= INT8_MIN && bias <= INT8_MAX)
        emit({0x48, 0x8d, 0x41, static_cast<uint8_t>(bias)});
    else if (bias >= INT32_MIN && bias <= INT32_MAX) {
        emit({0x48, 0x8d, 0x81});
        word(static_cast<uint32_t>(bias));
    } else {
        static_operand(10, step.args[1]);
        emit({0x48, 0x89, 0xc8, 0x4c, 0x29, 0xd0}); // mov rax,rcx / sub rax,r10
    }
    if (!step.guarded.operand) {
        emit({0xa8, mask}); // test al,7
        other.push_back(branch(0x85));
    }
    if (width <= INT8_MAX)
        emit({0x48, 0x83, 0xf8, static_cast<uint8_t>(width)});
    else if (width <= INT32_MAX) {
        emit({0x48, 0x3d}); // cmp rax,imm32
        word(static_cast<uint32_t>(width));
    } else {
        static_operand(10, ir::Arg::imm(width));
        emit({0x4c, 0x39, 0xd0}); // cmp rax,r10
    }
    if (!step.test_only) {
        emit({0x0f, static_cast<uint8_t>(step.guarded.condition + 16), 0xc0});
        emit({0x0f, 0xb6, 0xc0, 0x8d, 0x04, 0xc5});
        word(no);
    }
    if (!other.empty())
        slow.push_back({&step, std::move(other), bytes.size()});
}
} // namespace hap::x64::value_code

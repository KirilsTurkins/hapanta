#include "x64/value_plan.hpp"
#include "common/byte_window.hpp"
#include "common/value_node.hpp"

#include <algorithm>

namespace hap::x64::value_code {
namespace {
using namespace rt::transient;
using K = ir::Arg::Kind;
using Mode = Step::Mode;

// Work after pooling. The right operand then names a known byte
// literal, even when it appeared on the left in the source.
bool candidate(const Step& step) {
    return step.mode == Mode::invoke && !step.continuation && step.guarded.kind == Guarded::spelling &&
           step.guarded.tag == static_cast<uint8_t>(Layout::bytes) && step.guarded.operand &&
           step.guarded.operand <= 16 &&
           (step.helper == "hp_local_same" || step.helper == "hp_local_different");
}

struct Planner {
    const ir::Function& fn;
    Steps& steps;
    std::vector<size_t> definitions;
    std::vector<unsigned> uses;

    Planner(const ir::Function& body, Steps& plan)
        : fn(body), steps(plan), definitions(fn.values + 1, steps.size()), uses(fn.values + 1) {
        // Grouping redirected ordinary uses of retired words to
        // their original names. Scan backward so a dead alias does
        // not look like a second user. A saved alias still counts.
        for (size_t i = steps.size(); i-- > 0;) {
            if (auto id = fn.code[i].result) {
                definitions[id] = i;
                if (steps[i].mode == Mode::alias && fn.code[i].target == "hp_retire" &&
                    !steps[i].continuation && !uses[id])
                    continue;
            }
            if (steps[i].mode == Mode::skip)
                continue;
            for (const auto& arg : steps[i].args)
                if (arg.kind == K::value)
                    ++uses[arg.id()];
            for (auto id : steps[i].inputs())
                ++uses[static_cast<uint8_t>(id)];
        }
    }

    // Only constants, captures and aliases may separate producers.
    // In particular a request or checkpoint cannot move between the
    // original bounds test and the final comparison.
    size_t producer(const ir::Arg& arg, size_t before, std::string_view helper, unsigned reads = 1) const {
        if (arg.kind != K::value || uses[arg.id()] != reads)
            return steps.size();
        auto i = definitions[arg.id()];
        if (i >= before || steps[i].mode != Mode::invoke || steps[i].continuation ||
            steps[i].helper != helper)
            return steps.size();
        for (size_t k = i + 1; k < before; ++k) {
            const auto mode = steps[k].mode;
            if (fn.code[k].action != ir::Action::call || steps[k].continuation ||
                (mode != Mode::constant && mode != Mode::alias && mode != Mode::capture &&
                 mode != Mode::skip))
                return steps.size();
        }
        return i;
    }
    Word literal(const ir::Arg& arg, size_t before) const {
        if (arg.kind == K::immediate)
            return arg.bits;
        if (arg.kind != K::value || definitions[arg.id()] >= before)
            return 0;
        const auto& step = steps[definitions[arg.id()]];
        return step.mode == Mode::constant ? step.literal : 0;
    }
    bool fold(size_t at) {
        auto& op = steps[at];
        const auto take = producer(op.args[0], at, "hp_local_take");
        if (take == steps.size())
            return false;
        auto input = steps[take].args[1], count = steps[take].args[0];
        if (input.kind != K::value)
            return false;
        auto first = take;
        ByteMatch match;
        match.different = op.helper == "hp_local_different";
        const int64_t n = op.guarded.operand;
        const auto fixed = literal(count, take);
        if (fixed) {
            match.suffix = fixed == number_word(-n);
            if (!match.suffix && fixed != number_word(n))
                return false;
        } else {
            // min(n, length(input)) is important. Shorter inputs are
            // mismatches here, but an unclamped take can fail.
            const auto neg = producer(count, first, "hp_local_neg");
            if (neg < first) {
                match.suffix = true;
                first = neg;
                count = steps[neg].args[1];
            }
            const auto bound = producer(count, first, "hp_local_min");
            if (bound == steps.size())
                return false;
            const auto& args = steps[bound].args;
            const auto side = literal(args[0], bound) == number_word(n) ? 0u : 1u;
            if (literal(args[side], bound) != number_word(n))
                return false;
            const auto size = producer(args[1 - side], bound, "hp_local_length");
            if (size == steps.size() || steps[size].args[1].kind != K::value ||
                steps[size].args[1].id() != input.id())
                return false;
            match.clamped = true;
            first = size;
        }

        // A text scalar stores its UTF-8 bytes already. Never replace
        // text length with byte length or consume a shared encoding.
        const auto packed = producer(input, first, "hp_local_pack_bytes", match.clamped ? 2 : 1);
        if (packed < first) {
            input = steps[packed].args[1];
            match.text = true;
            first = packed;
        }
        for (auto i = first; i < at; ++i) {
            if (steps[i].mode != Mode::invoke)
                continue;
            steps[i] = Step{};
            steps[i].mode = Mode::skip;
        }
        op.helper = "hp_local_match_bytes";
        op.args[0] = input;
        op.args[2] = ir::Arg::imm(match.encode());
        op.guarded.kind = Guarded::byte_slice;
        op.guarded.tag = static_cast<uint8_t>(match.text ? Layout::text : Layout::bytes);
        return true;
    }
};
} // namespace

unsigned match_byte_slices(const ir::Function& fn, Steps& steps) {
    if (std::ranges::none_of(steps, candidate) ||
        std::ranges::none_of(steps, [](const Step& step) { return step.helper == "hp_local_take"; }))
        return 0;
    Planner planner(fn, steps);
    unsigned total = 0;
    for (size_t i = steps.size(); i-- > 0;)
        if (candidate(steps[i]) && planner.fold(i))
            ++total;
    return total;
}
} // namespace hap::x64::value_code

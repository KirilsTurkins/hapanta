#include "x64/value_plan.hpp"

#include <algorithm>
#include <stdexcept>

namespace hap::x64::value_code {
namespace {
using namespace ir;
using K = Arg::Kind;
using Mode = Step::Mode;

struct Interval {
    Id id;
    size_t start, end;
    unsigned weight;
    size_t preceding = 0;
};

// Each helper can clobber all volatile registers. Use only a few
// nonvolatile ones, and pay for a save and restore only if a sequence
// of intervals would otherwise access memory repeatedly. For one
// register, weighted interval scheduling finds the best disjoint set.
void allocate(Homes& homes, std::vector<Interval>& spans) {
    std::ranges::sort(spans, {}, &Interval::end);
    for (auto& span : spans) {
        auto first = std::ranges::upper_bound(spans, span.start, {}, &Interval::end);
        span.preceding = static_cast<size_t>(first - spans.begin());
    }
    std::vector<unsigned> score(spans.size() + 1);
    for (auto reg : {3u, 12u, 13u}) { // RBX, R12, R13
        for (size_t i = 0; i < spans.size(); ++i) {
            const auto& span = spans[i];
            score[i + 1] = std::max(score[i], score[span.preceding] + span.weight);
        }
        if (score.back() < 7)
            break;
        homes.preserved.push_back(reg);
        for (size_t i = spans.size(); i > 0;) {
            --i;
            if (score[i] == score[i + 1])
                continue;
            auto& span = spans[i];
            homes.reg[span.id] = reg;
            span.weight = 0;
            ++homes.assignments;
            i = span.preceding;
        }
    }
}
} // namespace

void place_values(const Function& fn, Steps& steps, const std::vector<size_t>& last,
                  const std::vector<bool>& saved, Homes& homes) {
    std::vector<unsigned> uses(last.size());
    std::vector<size_t> start(last.size());
    bool space = false;
    for (size_t i = 0; i < steps.size(); ++i) {
        const auto& step = steps[i];
        if (step.mode == Mode::skip)
            continue;
        space |= step.frame_read() || step.mode == Mode::record ||
                 ((step.mode == Mode::invoke || step.mode == Mode::gather) &&
                  (step.call.inputs & CallInfo::space));
        if (auto id = fn.code[i].result)
            start[id] = i + 1;
        if (step.payload)
            start.at(step.payload) = i + 1;
        for (const auto& arg : step.args)
            if (arg.kind == K::value)
                ++uses.at(arg.id());
    }

    // An input starts before the first instruction. A result becomes
    // available after consuming all inputs of its own instruction,
    // including the cold path of a guarded call. Branches only go
    // forward. A tail restart replaces both arguments before re-entry.
    homes.reg.resize(last.size());
    std::vector<Interval> spans;
    for (Id id = 2; id < last.size(); ++id) {
        if (!homes.slot[id] || saved[id] || !uses[id])
            continue;
        if (last[id] + 1 <= start[id])
            throw std::logic_error("invalid temporary value lifetime");
        spans.push_back({id, start[id], last[id] + 1, 1 + uses[id]});
    }
    allocate(homes, spans);
    homes.incoming[0] = !homes.keep_space && space;
    homes.incoming[1] = saved[1] || (!homes.keep_env && (uses[1] || homes.direct));
    homes.incoming[2] = saved[2] || uses[2];
    homes.incoming[3] = saved[3] || uses[3];

    // The slot table still contains logical identifiers. Checkpoints
    // and grouped operations require real slots and never address a
    // register by number. Compact the remaining stack intervals only
    // after register selection, reusing a slot after its final read.
    std::vector<size_t> until;
    for (size_t i = 0; i < steps.size(); ++i) {
        for (auto& index : steps[i].inputs()) {
            const auto id = static_cast<uint8_t>(index);
            const auto slot = homes.slot.at(id);
            if (!slot || slot > UINT8_MAX || homes.reg[id])
                throw std::logic_error("missing saved value slot");
            index = static_cast<char>(slot);
        }
        if (steps[i].mode == Mode::skip)
            continue;
        auto assign = [&](Id id) {
            if (!id || !homes.slot[id])
                return;
            if (homes.reg[id]) {
                homes.slot[id] = 0;
                return;
            }
            size_t slot = 0;
            while (slot < until.size() && until[slot] > i)
                ++slot;
            if (slot == until.size())
                until.push_back(0);
            until[slot] = last[id];
            homes.slot[id] = static_cast<unsigned>(slot + 4);
        };
        assign(fn.code[i].result);
        assign(steps[i].payload);
    }
    homes.count += static_cast<unsigned>(until.size());
}
} // namespace hap::x64::value_code

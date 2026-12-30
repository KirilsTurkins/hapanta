#pragma once

#include "x64/value_plan.hpp"

#include <algorithm>
#include <map>

namespace hap::x64::value_code {
// Edges are forward. At a merge the earliest incoming jump bounds
// the instructions that must have executed. Previous merges already
// discarded definitions another path could have skipped. Each private
// return is another forward edge to its enclosing join. An unknown
// predecessor conservatively starts a fresh region.
class ForwardEdges {
    std::map<std::string_view, size_t> earliest;

  public:
    size_t before(size_t i, const ir::Instruction& op) {
        if (op.action == ir::Action::jump_if || op.action == ir::Action::jump_unless ||
            (op.action == ir::Action::finish && !op.target.empty()))
            earliest.try_emplace(op.target, i);
        else if (op.action == ir::Action::label) {
            const auto incoming = earliest.find(op.target);
            return incoming == earliest.end() ? 0 : incoming->second;
        }
        return i;
    }
};

// These helpers inspect immutable values. Once a read has succeeded,
// the same operands describe the same result, even if a request has
// run in between. Never move a read out of a conditional arm.
class AvailableReads {
    struct Read {
        size_t position;
        ir::Id result;
        Step* step;
    };
    std::vector<Read> available;
    std::vector<Step*> selected;
    unsigned slots = 0;
    size_t after_request = 0, block = 0;
    ForwardEdges edges;
    // One past the earliest dominating entry at each depth. Zero is unknown.
    std::array<size_t, 2> checked{};

    static bool eligible(std::string_view op) {
        return op == "hp_local_field" || op == "hp_local_field_count" || op == "hp_local_field_names" ||
               op == "hp_local_dynamic_field" || op == "hp_local_form_part" || op == "hp_local_type" ||
               op == "hp_local_axis_count" || op == "hp_local_axis_item" || op == "hp_local_shape_item" ||
               op == "hp_local_shape_rank" || op == "hp_local_shape" || op == "hp_local_length" ||
               op == "hp_local_select" || op == "hp_local_has" || op == "hp_local_optional" ||
               op == "hp_local_probe_exists" || op == "hp_local_probe_value";
    }

    static bool equal(const ir::Arg& a, const ir::Arg& b) {
        return a.kind == b.kind && a.bits == b.bits && a.text == b.text;
    }

    // A successful required lookup witnesses one distinct key in this
    // immutable input. Earlier reads dominate us. A later key may also
    // guide an earlier lookup within one straight-line block, but never
    // across a branch that could skip it. The generated search checks
    // both the bounds and the full key and retries from the beginning.
    void offsets(Step& step) {
        using K = ir::Arg::Kind;
        if (step.helper != "hp_local_field" || step.args[0].kind != K::value ||
            step.args[2].kind != K::string)
            return;
        auto advance = [](Step& read) {
            if (read.field_slot < 63)
                ++read.field_slot;
        };
        for (auto read : available) {
            auto& prior = *read.step;
            if (prior.mode != Step::Mode::invoke || prior.helper != step.helper ||
                !equal(prior.args[0], step.args[0]) || prior.args[2].kind != K::string)
                continue;
            const auto order = prior.args[2].text.compare(step.args[2].text);
            if (order < 0)
                advance(step);
            else if (order > 0 && read.position >= block)
                advance(prior);
        }
    }

  public:
    void control(size_t i, const ir::Instruction& op, const Step& step) {
        // Reusing an existing value is safe across a request. Defining
        // another value early would also change the checkpoint inputs.
        if (step.continuation)
            after_request = i + 1;
        using ir::Action;
        if (op.action != Action::call || step.continuation || step.mode == Step::Mode::decline ||
            op.target == "hp_call_now" || op.target == "hp_io_now") {
            selected.clear();
            slots = 0;
        }
        if (step.continuation || op.action == Action::jump_if || op.action == Action::jump_unless ||
            op.action == Action::finish || op.action == Action::label)
            block = i + 1;
        const auto bound = edges.before(i, op);
        for (auto& witness : checked)
            if (step.continuation || witness > bound)
                witness = 0;
        while (!available.empty() && available.back().position >= bound)
            available.pop_back();
    }
    // Each child restores the parent's depth before execution continues.
    // Wrapper children need two free levels. A shallower check cannot
    // justify that entry. A dynamic fallback can succeed without taking
    // this particular guard, so it never supplies the original proof.
    void depth(size_t i, Step& step) {
        const bool direct = step.mode == Step::Mode::invoke && step.entry != Step::Entry::dispatch;
        const bool expanded = step.frame_read() && step.mode != Step::Mode::self;
        if ((!direct && !expanded) || step.continuation)
            return;
        auto& witness = checked[unsigned(step.in_wrapper)];
        step.depth_checked = witness || checked[1];
        if (!step.depth_checked && (step.entry == Step::Entry::closed || (expanded && !step.in_wrapper)))
            witness = i + 1;
    }

    // A previous call may have used its ordinary selector. Remember
    // either a checked binding or a miss. Only a bare pure equation
    // has an argument-independent choice for every later invocation.
    void selection(Step& step, Homes& homes) {
        using K = ir::Arg::Kind;
        const bool binary = step.pattern == CallPattern::binary;
        if (step.mode != Step::Mode::invoke || step.entry != Step::Entry::captured || step.continuation ||
            step.helper != "hp_local_known" || (!binary && step.pattern != CallPattern::unary) ||
            (step.args[1].kind != K::null) != binary || step.args[0].kind != K::value ||
            step.args[4].kind != K::address || step.args[4].bits)
            return;
        for (auto prior : selected) {
            if (prior->pattern != step.pattern || prior->in_wrapper != step.in_wrapper ||
                !equal(prior->args[0], step.args[0]) || !equal(prior->args[4], step.args[4]))
                continue;
            if (!prior->selection_slot) {
                prior->selection_slot = ++slots;
                homes.selections = std::max(homes.selections, slots);
            }
            step.selection_slot = prior->selection_slot;
            step.reuse_selection = true;
            // A nonzero slot reached this level and restored it.
            // A zero slot goes through the full helper each time.
            step.depth_checked = true;
            return;
        }
        selected.push_back(&step);
    }

    // An expanded call which reached its body already selected this
    // immutable verb and checked the method and arity. Its environment
    // can be reused by an identical selection in the same activation.
    // The later call still charges its budget and checks its own inputs.
    ir::Id binding(size_t i, ir::Id id, Step& step) {
        using K = ir::Arg::Kind;
        if (step.mode != Step::Mode::guarded_env || step.continuation || step.args[0].kind != K::value)
            return 0;
        const bool plain = step.helper == "hp_local_inline_env";
        const unsigned target = plain ? 1 : 4;
        if (step.args[target].kind != K::address || step.args[target].bits ||
            (!plain && !guarded_pattern(step.pattern)))
            return 0;
        for (auto read : available) {
            const auto& prior = *read.step;
            if (read.position < after_request || prior.mode != Step::Mode::guarded_env ||
                prior.pattern != step.pattern || prior.helper != step.helper ||
                !equal(prior.args[0], step.args[0]) || !equal(prior.args[target], step.args[target]) ||
                (plain && !equal(prior.args[2], step.args[2])))
                continue;
            if (plain) {
                step = Step{};
                step.mode = Step::Mode::budget;
            } else {
                step.args[0] = {};
                step.args[4] = {};
            }
            return read.result;
        }
        available.push_back({i, id, &step});
        return 0;
    }
    bool reuse(size_t i, ir::Id id, Step& step) {
        if (step.mode != Step::Mode::invoke || step.continuation || !eligible(step.helper))
            return false;
        // The fourth register always carries Space*. Any source
        // location here belongs to the ordinary, richly diagnosed IR.
        step.args[3] = {};
        const bool field = step.helper == "hp_local_optional";
        const bool path = step.helper == "hp_local_probe_value";
        for (auto read : available) {
            auto& prior = *read.step;
            const bool pair = ((field && prior.helper == "hp_local_has") ||
                               (path && prior.helper == "hp_local_probe_exists")) &&
                              read.position >= after_request && prior.mode == Step::Mode::invoke;
            if (pair) {
                // Both observations already validate the whole selector.
                // Keep the second answer at the first dominating lookup.
                const size_t count = field ? 3 : 2;
                if (!std::equal(prior.args.begin(), prior.args.begin() + count, step.args.begin(), equal))
                    continue;
                if (!prior.payload) {
                    prior.payload = id;
                    step = Step{};
                    step.mode = Step::Mode::skip;
                    return false;
                }
            } else if (prior.helper != step.helper || !std::ranges::equal(prior.args, step.args, equal))
                continue;
            step.mode = Step::Mode::alias;
            step.args = {ir::Arg::value(pair ? prior.payload : read.result)};
            step.helper.clear();
            return true;
        }
        offsets(step);
        available.push_back({i, id, &step});
        return false;
    }
};
} // namespace hap::x64::value_code

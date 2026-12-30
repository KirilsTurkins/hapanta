#include "x64/value_plan.hpp"
#include "x64/value_closures.hpp"

#include <algorithm>
#include <stdexcept>

namespace hap::x64::value_code {
namespace {
using namespace ir;
using Mode = Step::Mode;
using K = Arg::Kind;

// A small equation can delegate to an already selected nonrecursive
// entry. Its own instructions cannot inspect the depth, perform a
// request or recur. The child keeps its binding and parameter guards.
bool atom(const Step& step) {
    if (step.mode == Mode::alias || step.mode == Mode::constant || step.mode == Mode::vector_literal ||
        step.mode == Mode::capture)
        return true;
    return step.mode == Mode::invoke && !step.continuation &&
           (step.entry != Step::Entry::dispatch || call_info(step.helper).leaf);
}
bool eligible(const Function& fn, const Steps& steps) {
    if (fn.code.size() > 28 || fn.values > 36 || fn.code.back().action != Action::finish)
        return false;
    unsigned children = 0;
    for (size_t i = 0; i < steps.size(); ++i) {
        const auto& op = fn.code[i];
        // Limit duplication of guard and recovery code at each use.
        if (steps[i].entry != Step::Entry::dispatch && ++children > 2)
            return false;
        if (steps[i].mode != Mode::capture &&
            std::ranges::any_of(op.args, [](const auto& a) { return a.kind == K::value && a.id() == 1; }))
            return false;
        switch (op.action) {
        case Action::call:
            // A selected fault arm returns to the intact ordinary body
            // for the original diagnostic, without evaluating the rest.
            if (!atom(steps[i]) && !(steps[i].mode == Mode::decline && op.target == "hp_raise_text"))
                return false;
            break;
        case Action::label:
        case Action::finish:
        case Action::jump_if:
        case Action::jump_unless:
            break;
        default:
            return false;
        }
    }
    return true;
}
void substitute(Instruction& out, Step& step, const Instruction& call, Id base, Id env) {
    auto rename = [&](auto& args) {
        for (auto& arg : args) {
            if (arg.kind != K::value)
                continue;
            const auto id = arg.id();
            if (id == 1) {
                if (!env)
                    throw std::logic_error("missing inline environment");
                arg = Arg::value(env);
            } else
                arg = id < 4 ? call.args[id - 1] : Arg::value(base + id - 3);
            if (arg.kind != K::value)
                throw std::logic_error("missing inline argument");
        }
    };
    rename(out.args);
    rename(step.args);
    if (out.result)
        out.result += base - 3;
}
} // namespace

void Leaves::remember(const Function& fn, const Steps& steps, const Known& known) {
    const auto context = known.find(fn.symbol);
    if (context == known.end() || context->second.context == Context::assertion || !eligible(fn, steps))
        return;
    entries.emplace(fn.symbol, Leaf{&fn, steps});
}

// Expand only the transient entry. The original IR still owns the
// checked ordinary body, all source locations and the recovery suffixes.
// Preserve every existing SSA identity. New values occupy a disjoint
// interval and the returned value takes the call's original identity.
unsigned Leaves::expand(const Function& fn, Steps& steps, Function& body) const {
    constexpr size_t growth = 48;
    auto size = fn.code.size();
    // Select the sites before removing any environments. A growth
    // limit can leave one of several uses as a separate call.
    struct Selection {
        size_t index;
        const Leaf& leaf;
        bool checked, captured, branches;
    };
    std::vector<Selection> selected;
    auto values = fn.values;
    for (size_t i = 0; i < steps.size(); ++i) {
        const auto& call = fn.code[i];
        // Either cell of a typed dyad can still introduce a frame.
        // Keep a call boundary so lifting can resume at this site.
        if (paired_pattern(steps[i].pattern))
            continue;
        const bool checked = steps[i].entry == Step::Entry::captured && guarded_pattern(steps[i].pattern);
        const bool captured = checked || steps[i].helper == "hp_local_known";
        if ((!captured && steps[i].helper != "hp_local_closed") || !call.result)
            continue;
        auto found = entries.find(fn.direct_calls.at(call.result));
        if (found == entries.end())
            continue;
        const auto& leaf = found->second;
        const auto& source = *leaf.fn;
        const bool branches =
            std::ranges::any_of(source.code, [](auto& op) { return op.action == Action::label; });
        const auto extra = source.code.size() + (branches ? 2 : 0);
        if (size + extra > std::min<size_t>(260, fn.code.size() + growth) ||
            values + source.values - 3 + unsigned(captured) > 240)
            continue;
        selected.push_back({i, leaf, checked, captured, branches});
        size += extra;
        values += source.values - 3 + unsigned(captured);
    }
    if (selected.empty())
        return 0;
    PrivateRules locals(fn, steps);
    for (const auto& site : selected)
        if (site.captured)
            locals.select(site.index, *site.leaf.fn);
    locals.eliminate(steps);

    Steps result;
    body.values = fn.values;
    size_t unchanged = 0;
    auto retain = [&](size_t end) {
        for (; unchanged < end; ++unchanged) {
            body.code.push_back(fn.code[unchanged]);
            result.push_back(std::move(steps[unchanged]));
        }
    };
    for (const auto& [i, leaf, checked, captured, branches] : selected) {
        const auto& call = fn.code[i];
        const auto& source = *leaf.fn;
        const auto local = captured ? locals.captures(call.args[0]) : nullptr;
        retain(i);
        const auto prefix = "$inline_" + std::to_string(call.result) + "_";
        const auto merge = prefix + "result";
        // Charge this call once. Only an actual child call needs
        // to expose the expanded equation's depth to another method.
        auto& begin = body.code.emplace_back();
        begin.target = "hp_inline_begin";
        if (local) {
            if (checked)
                begin.args = {Arg{}, call.args[1], call.args[2]};
            auto& entry = result.emplace_back(checked ? Mode::guarded_env : Mode::budget, begin);
            entry.pattern = steps[i].pattern;
            entry.private_rule = true;
        } else if (captured) {
            begin.result = ++body.values;
            if (checked) {
                // Check the actual binding and both original operands
                // before making any of the leaf's facts visible.
                begin.args = steps[i].args;
                begin.args[5] = {};
                result.emplace_back(Mode::guarded_env, begin).pattern = steps[i].pattern;
            } else {
                begin.args = {call.args[0], steps[i].args[4], Arg::imm(call.args[1].kind == K::value)};
                auto& entry = result.emplace_back("inline_env", begin);
                entry.mode = Mode::guarded_env;
                entry.pattern = call.args[1].kind == K::value ? CallPattern::binary : CallPattern::unary;
            }
        } else
            result.emplace_back(Mode::budget, begin);
        const auto env = begin.result;
        for (size_t j = 0; j < source.code.size(); ++j) {
            auto out = source.code[j];
            auto step = leaf.steps[j];
            step.in_wrapper = step.entry != Step::Entry::dispatch;
            if (local && step.mode == Mode::capture) {
                out.target = "hp_retire";
                out.args = {local->at(step.literal / sizeof(Word))};
                out.result += body.values - 3;
                step = Step(Mode::alias, out);
            } else
                substitute(out, step, call, body.values, env);
            if (out.action == Action::label || out.action == Action::jump_if ||
                out.action == Action::jump_unless)
                out.target = prefix + out.target;
            if (out.action == Action::finish && branches) {
                // All exits yield RAX to one join. Keep each arm's SSA
                // values local and let the caller use just the result.
                out.target = merge;
            } else if (out.action == Action::finish) {
                out.action = Action::call;
                out.result = call.result;
                out.target = "hp_retire";
                step = Step(Mode::alias, out);
            }
            body.code.push_back(std::move(out));
            result.push_back(std::move(step));
        }
        if (branches) {
            auto& label = body.code.emplace_back();
            label.action = Action::label;
            label.target = merge;
            result.emplace_back(Mode::branch, label);
            auto& join = body.code.emplace_back();
            join.target = "hp_inline_join";
            join.result = call.result;
            result.emplace_back(Mode::join, join);
        }
        body.values += source.values - 3;
        unchanged = i + 1;
    }
    retain(steps.size());
    // Calls inside a retained region keep their original result
    // identities. An eligible leaf cannot introduce a new call.
    body.direct_calls = fn.direct_calls;
    body.title = fn.title;
    body.symbol = fn.symbol;
    steps = std::move(result);
    return static_cast<unsigned>(selected.size());
}
} // namespace hap::x64::value_code

#pragma once

#include "x64/value_plan.hpp"
#include "common/byte_window.hpp"

namespace hap::x64::value_code {
// Walk back only over private, contiguous producers. A captured input,
// literal or retirement alias cannot fail. Never move a check past
// another calculation, a branch, a request or a saved recovery input.
struct WindowPlanner {
    Steps& steps;
    std::span<const size_t> definitions, region;
    std::span<const unsigned> uses;

    size_t producer(const ir::Arg& arg, size_t before) const {
        if (arg.kind != ir::Arg::Kind::value || uses[arg.id()] != 1)
            return steps.size();
        auto at = definitions[arg.id()];
        if (at >= before || region[at] != region[before] || steps[at].mode != Step::Mode::invoke)
            return steps.size();
        for (auto k = at + 1; k < before; ++k) {
            const auto mode = steps[k].mode;
            if (mode != Step::Mode::constant && mode != Step::Mode::capture && mode != Step::Mode::alias &&
                mode != Step::Mode::skip)
                return steps.size();
        }
        return at;
    }

    void fold(size_t at) const {
        using namespace rt::transient;
        using ir::Arg;
        using K = Arg::Kind;
        auto& consumer = steps[at];
        ByteWindow window;
        window.to_text = consumer.helper == "hp_local_decode";
        auto top = at;
        if (window.to_text) {
            const auto& form = consumer.args[0];
            if (form.kind != K::value || definitions[form.id()] >= at)
                return;
            const auto& target = steps[definitions[form.id()]];
            if (target.mode != Step::Mode::constant || target.literal != form_word(rt::Kind::text))
                return;
            top = producer(consumer.args[1], at);
            if (top == steps.size())
                return;
        }
        const auto& op = steps[top];
        auto start = top;
        Arg input, a, b;
        auto action = [](const Step& step) {
            if (step.helper == "hp_local_drop")
                return SliceOp::drop;
            if (step.helper == "hp_local_take")
                return SliceOp::take;
            return SliceOp::none;
        };
        if (op.helper == "hp_local_select") {
            const auto& label = op.args[2];
            if (label.kind != K::null && (label.kind != K::string || !label.text.empty()))
                return;
            start = producer(op.args[1], top);
            if (start == steps.size() || steps[start].helper != "hp_local_range")
                return;
            window.first = SliceOp::range;
            input = op.args[0];
            a = steps[start].args[0];
            b = steps[start].args[1];
        } else if (window.to_text && action(op) != SliceOp::none) {
            window.first = action(op);
            input = op.args[1];
            a = op.args[0];
            auto inner = producer(input, top);
            if (inner < steps.size() && action(steps[inner]) != SliceOp::none) {
                start = inner;
                window.second = window.first;
                window.first = action(steps[inner]);
                b = a;
                a = steps[inner].args[0];
                input = steps[inner].args[1];
            }
        } else if (window.to_text && op.helper == "hp_local_pack_bytes") {
            input = op.args[1];
            window.from_text = true;
        } else
            return;

        auto discard = [&](size_t i) {
            steps[i] = Step{};
            steps[i].mode = Step::Mode::skip;
        };
        if (!window.from_text) {
            auto source = producer(input, start);
            if (source < steps.size() && steps[source].helper == "hp_local_pack_bytes") {
                window.from_text = true;
                input = steps[source].args[1];
                discard(source);
            }
        }
        if (start != top)
            discard(start);
        if (top != at)
            discard(top);
        consumer.helper = "hp_local_window";
        consumer.args = {input, a, b, Arg{}, Arg::imm(window.encode())};
    }
};
} // namespace hap::x64::value_code

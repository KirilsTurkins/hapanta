#include "machine/integers.hpp"
#include "common/host_calls.hpp"

#include <charconv>
#include <limits>

namespace hap::machine {
namespace {
using Op = IntegerFlow::Op;
using Step = IntegerFlow::Step;

Step source(const ir::Instruction& op) {
    if (op.target == "hp_call")
        return {Op::apply};
    if (op.target == "hp_system_project")
        return {Op::project};
    if (op.target == "hp_length")
        return {Op::length};
    if (op.target == "hp_transposed_length")
        return {Op::trailing};
    if (op.target == "hp_widen")
        return {Op::widen};
    if (op.target == "hp_number" && op.args[1].kind == ir::Arg::Kind::string && op.args[2].text == "ℤ") {
        int64_t n;
        const auto& text = op.args[1].text;
        const auto end = text.data() + text.size();
        auto [p, ec] = std::from_chars(text.data(), end, n);
        if (p == end && ec == std::errc{})
            return {Op::literal, n};
    }
    return {};
}
Op calculation(const std::string& target) {
    if (target == "hp_add")
        return Op::add;
    if (target == "hp_sub")
        return Op::sub;
    if (target == "hp_mul")
        return Op::mul;
    if (target == "hp_min")
        return Op::minimum;
    if (target == "hp_max")
        return Op::maximum;
    return Op::ordinary;
}
} // namespace

IntegerFlow::IntegerFlow(const ir::Function& fn, bool enabled) : values(size_t(fn.values) + 1) {
    if (!enabled)
        return;
    // A single consuming instruction may read a value twice (e.g. x*x).
    // Only the first input of hp_retire is a value use. Its remaining
    // arguments release payloads on their last use. The first member
    // of a temporary is a handle, null or a private scalar marker.
    constexpr auto shared = std::numeric_limits<size_t>::max();
    std::vector<size_t> user(values.size());
    size_t index = 0;
    for (const auto& op : fn.code) {
        ++index;
        for (const auto& a : op.args)
            if (a.kind == ir::Arg::Kind::value && a.id() && (op.target != "hp_retire" || &a == &op.args[0])) {
                auto& at = user.at(a.id());
                at = !at || at == index ? index : shared;
            }
    }
    index = 0;
    for (const auto& op : fn.code) {
        ++index;
        if (op.action != ir::Action::call || !op.result)
            continue;
        auto& step = values.at(op.result);
        if (op.target == "hp_retire" && op.args[0].kind == ir::Arg::Kind::value &&
            user.at(op.args[0].id()) == index && values.at(op.args[0].id()).op != Op::ordinary) {
            step.op = Op::relay;
            continue;
        }
        auto input = [&](const ir::Arg& a) {
            return a.kind == ir::Arg::Kind::value && a.id() && user.at(a.id()) == index &&
                   values.at(a.id()).op != Op::ordinary;
        };
        // A small record can own a fresh integer directly. Dynamic calls
        // still run in their original positions and can return any form.
        if (op.target.starts_with("hp_fields_") && op.target.size() == 11 && op.target.back() >= '1' &&
            op.target.back() <= '4') {
            constexpr unsigned indices[]{0, 1, 4, 5};
            auto count = unsigned(op.target.back() - '0');
            bool available = true;
            for (unsigned j = 0; j < count; ++j)
                available &= input(op.args[indices[j]]);
            if (available) {
                for (unsigned j = 0; j < count; ++j)
                    values[op.args[indices[j]].id()].temporary = true;
                step.fields = count;
                ++records;
            }
            continue;
        }
        const auto kind = calculation(op.target);
        if (kind == Op::ordinary) {
            step = source(op);
            continue;
        }
        if (op.args[2].kind != ir::Arg::Kind::null || !input(op.args[0]) || !input(op.args[1]))
            continue;
        values[op.args[0].id()].temporary = true;
        values[op.args[1].id()].temporary = true;
        step.op = kind;
        ++calculations;
    }
    // A chain of last-use cleanups returns its first argument unchanged.
    for (auto it = fn.code.rbegin(); it != fn.code.rend(); ++it) {
        const auto& step = values[it->result];
        if (step.temporary && step.op == Op::relay)
            values[it->args[0].id()].temporary = true;
    }
    for (auto& step : values) {
        if (!step.temporary && !step.fields && step.op < Op::add)
            step = {};
        if (step.op == Op::apply)
            ++calls;
    }
    // A successful raw query proves the argument is a physical,
    // unleased timer. Reuse just that proof, in one straight-line
    // region and only while the original slot is still live.
    const ir::Instruction* previous = nullptr;
    index = 0;
    for (const auto& op : fn.code) {
        ++index;
        if (op.action != ir::Action::call) {
            previous = nullptr;
            continue;
        }
        auto& step = values[op.result];
        if (step.op != Op::project)
            continue;
        const auto& a = op.args;
        const auto* api = host::get(a[4].bits);
        if (!api || api->abi != host::Abi::query_i64 || a[2].kind != ir::Arg::Kind::address ||
            a[2].text != api->symbol || a[4].kind != ir::Arg::Kind::immediate)
            continue;
        if (previous && user[previous->result] > index && user[previous->result] != shared &&
            previous->args[4].bits == a[4].bits) {
            bool same = true;
            for (auto k : {0, 1, 5})
                same &= a[k].kind == ir::Arg::Kind::value && previous->args[k].kind == ir::Arg::Kind::value &&
                        a[k].id() == previous->args[k].id();
            if (same) {
                values[previous->result].physical_query = true;
                step.physical_query = true;
                step.previous_query = previous->result;
                ++paired_queries;
            }
        }
        previous = &op;
    }
}
} // namespace hap::machine

#include "machine/frame.hpp"
#include "machine/integers.hpp"
#include "common/integer_slot.hpp"
#include "common/handle.hpp"

#include <algorithm>
#include <stdexcept>

namespace hap::machine {
size_t capture_offset(uint64_t packed) {
    // The upper word is the size of the environment. Only the low word
    // identifies the one-based capture slot verified by ir::verify_captures.
    const auto ordinal = static_cast<uint32_t>(packed);
    if (!ordinal || ordinal > (packed >> 32))
        throw std::logic_error("invalid capture slot");
    return (ordinal - 1) * sizeof(rt::V);
}

Frame layout(const ir::Function& fn, const IntegerFlow* integers) {
    auto temporary = [&](ir::Id id) { return integers && integers->values.at(id).temporary; };
    // All branches jump forward. Live intervals end at the last textual
    // use, including uses in the guarded path.
    std::vector<size_t> end(size_t(fn.values) + 1);
    std::vector<bool> defined(end.size());
#ifdef __aarch64__
    // All ordinary inputs fit in x0...x5. Reserve one word exclusively
    // for the rejected result of a projected system call.
    unsigned outgoing = 8;
#elif defined(_WIN32)
    unsigned outgoing = 32;
#else
    // System V passes all six ordinary arguments in registers. A projected
    // request adds one stack argument and a distinct rejected result.
    unsigned outgoing = 16;
#endif
    for (unsigned i = 1; i <= 3; ++i)
        defined.at(i) = true;
    for (size_t p = 0; p < fn.code.size(); ++p) {
        const auto& op = fn.code[p];
#ifdef _WIN32
        // A projected request receives one private result slot for a
        // rejected alternative, immediately after its seventh argument.
        if (op.target == "hp_system_project")
            outgoing = std::max(outgoing, 64u);
        if (integers) {
            const auto& step = integers->values.at(op.result);
            if (step.op == IntegerFlow::Op::apply)
                outgoing = std::max(outgoing, 40u);
            if (step.fields)
                outgoing = std::max(outgoing, 48u);
        }
        for (unsigned j = 4; j < op.args.size(); ++j)
            if (op.args[j].kind != ir::Arg::Kind::null)
                outgoing = std::max(outgoing, 8u * (j + 1));
#endif
        for (const auto& a : op.args) {
            if (a.kind != ir::Arg::Kind::value || !a.id())
                continue;
            if (!defined.at(a.id()))
                throw std::logic_error("SSA value used before definition");
            end[a.id()] = p + 1;
        }
        if (op.result) {
            if (defined.at(op.result))
                throw std::logic_error("multiple definitions of an SSA value");
            defined[op.result] = true;
        }
    }
    Frame f{outgoing, std::vector<unsigned>(end.size()), std::vector<bool>(end.size())};
    // A native call returns its handle or branch predicate in the return register. The
    // next instruction can consume it directly, even in several ABI slots.
    // An early return may need that register for its predicate before loading a
    // different result. Only the predicate can be forwarded there.
    for (size_t p = 0; p + 1 < fn.code.size(); ++p) {
        const auto id = fn.code[p].result;
        if (!id || end[id] != p + 2 || temporary(id))
            continue;
        const auto& next = fn.code[p + 1];
        if ((next.action == ir::Action::exit_if || next.action == ir::Action::exit_unless) &&
            next.args[0].id() != id)
            continue;
        f.forwarded[id] = true;
    }
    // Never hand half an integer temporary to an ordinary value.
    std::vector<unsigned> handles, pairs;
    auto available = [&](ir::Id id) -> std::vector<unsigned>& { return temporary(id) ? pairs : handles; };
    auto acquire = [&](ir::Id id) {
        if (!id || !end[id] || f.forwarded[id])
            return;
        auto& free = available(id);
        if (free.empty()) {
            if (f.size > INT32_MAX - 16u)
                throw std::runtime_error(fn.title + ": frame exceeds the native offset range");
            f.slots[id] = f.size;
            f.size += temporary(id) ? unsigned(sizeof(rt::IntegerSlot)) : 8u;
        } else {
            f.slots[id] = free.back();
            free.pop_back();
        }
    };
    for (ir::Id i = 1; i <= 3; ++i)
        acquire(i);
    for (size_t p = 0; p < fn.code.size(); ++p) {
        const auto& op = fn.code[p];
        for (const auto& a : op.args) {
            if (a.kind == ir::Arg::Kind::value && a.id() && end[a.id()] == p + 1) {
                if (!f.forwarded[a.id()])
                    available(a.id()).push_back(f.slots[a.id()]);
                end[a.id()] = 0;
            }
        }
        acquire(op.result);
    }
#ifdef __aarch64__
    if (f.size % 16)
#else
    if (f.size % 16 == 0)
#endif
        f.size += 8;

    return f;
}
} // namespace hap::machine

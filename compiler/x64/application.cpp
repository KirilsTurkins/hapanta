#include "x64/integers.hpp"
#include "x64/continuations.hpp"
#include "x64/generate.hpp"
#include "machine/frame.hpp"

namespace hap::x64 {
namespace {
class Application : public IntegerEmitter {
    static constexpr auto& inputs = host_call::registers;
    static constexpr unsigned result_slot = host_call::slot(6) + 8;
    void stack(unsigned reg, ir::Id id, bool load) {
        const auto offset = frame.slots.at(id);
        if (!offset) {
            if (load)
                throw std::logic_error("missing slot in generated application");
            return;
        }
        local(load ? 0x8b : 0x89, reg, offset);
    }
    void arg(unsigned reg, const ir::Arg& a) {
        using K = ir::Arg::Kind;
        const unsigned r = reg & 7;
        if (a.kind == K::address || a.kind == K::string) {
            address(reg, a.kind == K::address ? a.text : image.string(a.text));
        } else if (a.bits == 0) {
            if (reg >= 8)
                byte(0x45);
            byte(0x31);
            byte(0xc0 | (r << 3) | r);
        } else if (a.kind == K::value) {
            if (!frame.forwarded.at(a.id()))
                stack(reg, a.id(), true);
            else if (reg) {
                byte(reg >= 8 ? 0x49 : 0x48);
                byte(0x89);
                byte(0xc0 | r); // mov argument, rax
            }
        } else if (a.bits <= UINT32_MAX) {
            if (reg >= 8)
                byte(0x41);
            byte(0xb8 | r);
            word(static_cast<uint32_t>(a.bits));
        } else {
            byte(reg >= 8 ? 0x49 : 0x48);
            byte(0xb8 | r);
            obj::put64(bytes, a.bits);
        }
    }

    // The first argument points to the restored handles. Each entry writes
    // just the live destinations into the original function's frame.
    // A reply forwarded to the next instruction must still be in RAX.
    void restore(const Continuation& point) {
        for (size_t i = 0; i < point.destinations.size(); ++i) {
            const auto displacement = static_cast<unsigned>((i + 1) * sizeof(void*));
            if (displacement < 128) {
                emit({0x48, 0x8b, static_cast<uint8_t>(0x40 | inputs[0])});
                byte(displacement);
            } else {
                emit({0x48, 0x8b, static_cast<uint8_t>(0x80 | inputs[0])});
                word(displacement);
            }
            stack(0, point.destinations[i], false);
        }
        emit({0x48, 0x8b, static_cast<uint8_t>(inputs[0])});
        stack(0, point.reply(), false);
        if (point.alias)
            stack(0, point.alias, false);
    }

    // One ordinary body serves every recovery point. The fourth
    // argument is the unique SSA id of the last committed reply.
    std::vector<size_t> landings(const ir::Function& fn, Resumptions points) {
        std::vector<size_t> offsets(fn.code.size(), SIZE_MAX);
        for (auto point : points) {
            const bool last = point == points.back();
            size_t skip = 0;
            if (!last) {
                if constexpr (inputs[3] >= 8)
                    byte(0x41);
                emit({0x80, static_cast<uint8_t>(0xf8 | (inputs[3] & 7)), point->reply()});
                skip = branch(0x85);
            }
            restore(*point);
            auto& target = offsets.at(point->start);
            if (target != SIZE_MAX)
                throw std::logic_error("duplicate request landing");
            target = branch(0);
            if (!last)
                here(skip);
        }
        return offsets;
    }

    unsigned recoverable = 0;
    bool monad_slot(const ir::Instruction& op) {
        const auto& args = op.args;
        using K = ir::Arg::Kind;
        if (args[1].kind != K::null || args[0].kind != K::value || args[2].kind != K::value ||
            args[3].kind != K::string || frame.forwarded.at(args[0].id()) || frame.forwarded.at(args[2].id()))
            return false;
        // Handle slots and integer pairs use disjoint storage. Both
        // arguments are still available if the native method declines.
        auto prepare = [&] {
            arg(inputs[0], args[0]);
            arg(inputs[1], args[2]);
            arg(inputs[2], args[3]);
            local(0x8d, inputs[3], frame.slots.at(op.result));
        };
        prepare();
        call("hp_monad_slot");
        emit({0x84, 0xc0});
        auto done = branch(0x85);
        prepare();
        call("hp_resume_monad");
        here(done);
        ++recoverable;
        return true;
    }
    void commit_argument(unsigned index) {
        if (host_call::on_stack(index))
            local(0x89, 10, host_call::slot(index));
    }
    void arguments(const ir::Instruction& op) {
        const auto& args = op.args;
        for (unsigned i = 0; i < 4; ++i)
            arg(inputs[i], args[i]);
        for (unsigned i = 4; i < args.size(); ++i) {
            if (args[i].kind == ir::Arg::Kind::null)
                continue;
            arg(host_call::destination(i), args[i]);
            commit_argument(i);
        }
    }
    void query(const ir::Instruction& op, Step step, std::vector<size_t>& exits) {
        const auto& args = op.args;
        const auto out = frame.slots.at(op.result);
        // All three handle operands occur in both calls and therefore
        // live in real frame slots across the capability check.
        for (auto index : {0, 1, 5})
            if (frame.forwarded.at(args[index].id()))
                throw std::logic_error("query operand in transient register");
        if (step.previous_query) {
            local(0x8d, inputs[0], frame.slots.at(step.previous_query));
            call("hp_repeat_query");
        } else {
            arg(inputs[0], args[0]);
            arg(inputs[1], args[1]);
            call("hp_permit_query");
        }
        emit({0x84, 0xc0});
        auto ordinary = branch(0x84);
        // The host adapter receives a pointer to the actual
        // result word. Invoke once here, even on an unavailable reply.
        emit({0x31, 0xc0});
        local(0x89, 0, out);
        local(0x8d, inputs[1], out + offsetof(rt::IntegerSlot, value));
        call(args[2].text);
        emit({0x85, 0xc0});
        auto accepted = branch(0x85);
        arg(inputs[0], args[5]);
        arg(inputs[1], args[3]);
        local(0x8d, inputs[2], out);
        call("hp_query_unavailable");
        auto handled = branch(0);
        here(ordinary);
        arguments(op);
        local(0x8d, 10, out);
        commit_argument(6);
        call("hp_system_slot");
        here(handled);
        emit({0x48, 0x85, 0xc0});
        exits.push_back(branch(0x85));
        here(accepted);
    }

  public:
    Application(obj::Image& out, const ir::Function& fn, bool optimize) : IntegerEmitter(out, fn, optimize) {}
    unsigned calculations() const {
        return integers.calculations;
    }
    void describe(const ir::Function& fn, Report& report) const {
        if (recoverable)
            report.details.push_back(fn.title +
                                     "  caller recovery for monadic slots=" + std::to_string(recoverable));
        if (integers.paired_queries)
            report.details.push_back(fn.title +
                                     "  repeated signed queries=" + std::to_string(integers.paired_queries));
        if (integers.calls || integers.records)
            report.details.push_back(fn.title +
                                     "  local integer slots  calls=" + std::to_string(integers.calls) +
                                     ", records=" + std::to_string(integers.records));
    }
    void emit_body(const ir::Function& fn, Resumptions points = {}) {
        using A = ir::Action;
        const auto& symbol = points.empty() ? fn.symbol : points.front()->symbol;
        const auto begin = start(symbol, fn.visible);
        adjust(frame.size, true);
        const auto prolog = static_cast<uint8_t>(bytes.size() - begin);
        for (unsigned i = points.empty() ? 0u : 1u; i < 3; ++i)
            stack(inputs[i], i + 1, false);
        bool reachable = points.empty();
        const auto entries = reachable ? std::vector<size_t>{} : landings(fn, points);
        std::map<std::string, std::vector<size_t>> pending;
        std::vector<size_t> exits;
        for (size_t i = 0; i < fn.code.size(); ++i) {
            const auto& op = fn.code[i];
            if (!entries.empty() && entries[i] != SIZE_MAX) {
                here(entries[i]);
                reachable = true;
            }
            if (!reachable && (op.action != A::label || !pending.contains(op.target)))
                continue;
            reachable = entries.empty() || op.action != A::finish;
            const auto& args = op.args;
            const auto step = integers.values.at(op.result);
            switch (op.action) {
            case A::call:
                if (step.op == Method::apply) {
                    if (monad_slot(op))
                        break;
                    for (unsigned j = 0; j < 4; ++j)
                        arg(inputs[j], args[j]);
                    local(0x8d, host_call::destination(4), frame.slots.at(op.result));
                    commit_argument(4);
                    call("hp_call_slot");
                    break;
                }
                if (step.fields) {
                    constexpr unsigned indices[]{0, 1, 4, 5};
                    for (unsigned j = 0; j < 4; ++j) {
                        auto reg = host_call::destination(indices[j]);
                        if (j < step.fields)
                            local(0x8d, reg, frame.slots.at(args[indices[j]].id()));
                        else
                            arg(reg, ir::Arg{});
                        commit_argument(indices[j]);
                    }
                    arg(inputs[2], args[2]);
                    arg(inputs[3], args[3]);
                    call("hp_slot_record");
                    stack(0, op.result, false);
                    break;
                }
                if (step.op == Method::relay) {
                    // hp_retire accepts null and scalar markers. Only
                    // boxed operands own memory. Keep the two words
                    // together even if the allocator changes slots.
                    for (unsigned j = 0; j < 4; ++j)
                        arg(inputs[j], args[j]);
                    call("hp_retire");
                    auto from = frame.slots.at(args[0].id()), to = frame.slots.at(op.result);
                    if (from != to) {
                        local(0x8b, 1, from + 8);
                        store_integer(to);
                    }
                    break;
                }
                if (step.op == Method::literal) {
                    literal(frame.slots.at(op.result), step.literal);
                    break;
                }
                if (step.op >= Method::add) {
                    calculate(op, step);
                    if (!step.temporary)
                        stack(0, op.result, false);
                    break;
                }
                if (step.op == Method::widen || step.op == Method::length || step.op == Method::trailing) {
                    local(0x8d, inputs[0], frame.slots.at(op.result));
                    arg(inputs[1], args[1]);
                    arg(inputs[2], ir::Arg::imm(step.op == Method::trailing));
                    arg(inputs[3], args[3]);
                    call(step.op == Method::widen ? "hp_slot_widen" : "hp_slot_length");
                    break;
                }
                if (op.target == "hp_capture" && args[1].kind == ir::Arg::Kind::immediate) {
                    // Verification proves the ordinal, environment size
                    // and field name for every caller and loop body.
                    const auto offset = machine::capture_offset(args[1].bits);
                    arg(0, args[0]);
                    if (offset > INT32_MAX) {
                        arg(10, ir::Arg::imm(offset));
                        emit({0x4c, 0x01, 0xd0}); // add rax,r10
                    } else if (offset > 127) {
                        emit({0x48, 0x8d, 0x80});
                        word(static_cast<uint32_t>(offset));
                    } else if (offset) {
                        emit({0x48, 0x8d, 0x40});
                        byte(static_cast<unsigned>(offset));
                    }
                    stack(0, op.result, false);
                    break;
                }
                if (step.physical_query) {
                    query(op, step, exits);
                    break;
                }
                arguments(op);
                if (step.op == Method::project) {
                    local(0x8d, 10, frame.slots.at(op.result));
                    commit_argument(6); // seventh argument points to the local result
                    call("hp_system_slot");
                    emit({0x48, 0x85, 0xc0});
                    exits.push_back(branch(0x85)); // rejected alternative in RAX
                    break;
                }
                if (op.target == "hp_system_project") {
                    // A non-null reply is already the requested payload.
                    // Otherwise return the intact alternative without
                    // performing the request a second time.
                    local(0x8d, 10, result_slot);
                    commit_argument(6);
                    call(op.target);
                    emit({0x48, 0x85, 0xc0});
                    const auto matched = branch(0x85);
                    local(0x8b, 0, result_slot);
                    exits.push_back(branch(0));
                    here(matched);
                } else
                    call(op.target);
                if (op.result)
                    stack(0, op.result, false);
                break;
            case A::finish:
                arg(0, args[0]);
                if (&op != &fn.code.back())
                    exits.push_back(branch(0));
                break;
            case A::jump_if:
            case A::jump_unless:
                arg(0, args[0]);
                emit({0x48, 0x85, 0xc0});
                pending[op.target].push_back(branch(op.action == A::jump_if ? 0x85 : 0x84));
                break;
            case A::exit_if:
            case A::exit_unless: {
                arg(0, args[0]);
                emit({0x48, 0x85, 0xc0});
                const auto skip = branch(op.action == A::exit_if ? 0x84 : 0x85);
                arg(0, args[1]);
                exits.push_back(branch(0));
                here(skip);
                break;
            }
            case A::label:
                for (const auto& use : pending[op.target])
                    here(use);
                pending.erase(op.target);
                break;
            }
        }
        if (!pending.empty() || fn.code.empty() || fn.code.back().action != A::finish)
            throw std::logic_error("missing result or label in " + fn.title);
        for (auto use : exits)
            here(use);
        adjust(frame.size, false);
        byte(0xc3);
        finish();
        image.frame(symbol, bytes.size() - begin, prolog, frame.size);
    }
};
} // namespace

void emit_recovery(obj::Image& image, const ir::Function& fn, Resumptions points) {
    // All values here are handles, including restored integers. This
    // entry never expects an unboxed temporary from the fast method.
    Application(image, fn, false).emit_body(fn, points);
}

void emit_function(obj::Image& image, const ir::Function& fn, bool optimize, Report& report) {
    Application emitter(image, fn, optimize);
    emitter.emit_body(fn);
    emitter.describe(fn, report);
    if (auto n = emitter.calculations())
        report.details.push_back(fn.title + "  local exact arithmetic  operations=" + std::to_string(n));
}
} // namespace hap::x64

#pragma once
#include "x64/encoder.hpp"
#include "x64/host_call.hpp"
#include "machine/frame.hpp"
#include "machine/integers.hpp"
#include "common/integer_slot.hpp"

namespace hap::x64 {
// Keep proven local exact arithmetic in signed machine words. Only
// handles may cross a call boundary that does not know this private ABI.
class IntegerEmitter : public Encoder {
  protected:
    using Method = machine::IntegerFlow::Op;
    using Step = machine::IntegerFlow::Step;
    const machine::IntegerFlow integers;
    const machine::Frame frame;

    IntegerEmitter(obj::Image& os, const ir::Function& fn, bool optimize)
        : Encoder(os), integers(fn, optimize), frame(machine::layout(fn, &integers)) {}

    // [rsp + displacement], with an optional REX register extension.
    void local(unsigned opcode, unsigned reg, unsigned displacement) {
        byte(reg >= 8 ? 0x4c : 0x48);
        byte(opcode);
        byte((displacement < 128 ? 0x44 : 0x84) | ((reg & 7) << 3));
        byte(0x24);
        if (displacement < 128)
            byte(displacement);
        else
            word(displacement);
    }
    void address(unsigned reg, const std::string& symbol) {
        byte(reg >= 8 ? 0x4c : 0x48);
        emit({0x8d, static_cast<uint8_t>(5 | ((reg & 7) << 3))});
        ref(symbol);
    }
    void literal(unsigned offset, int64_t n) {
        emit({0x31, 0xc0, 0x48, 0xb9});
        obj::put64(bytes, uint64_t(n));
        store_integer(offset);
    }
    // RAX is zero on both the literal and the successful arithmetic path.
    void store_integer(unsigned offset) {
        local(0x89, 0, offset);
        local(0x89, 1, offset + offsetof(rt::IntegerSlot, value));
    }
    void calculate(const ir::Instruction& op, Step step) {
        const auto x = frame.slots.at(op.args[0].id()), y = frame.slots.at(op.args[1].id());
        const auto destination = frame.slots.at(op.result);
        // Both inputs remain live until the arithmetic succeeds. Even
        // when the allocator reuses x or y for the result, the fallback
        // sees their complete original values.
        local(0x8b, 0, x);
        if (x != y)
            local(0x0b, 0, y);
        else
            emit({0x48, 0x85, 0xc0});
        auto boxed = branch(0x85);
        local(0x8b, 1, x + offsetof(rt::IntegerSlot, value));
        local(0x8b, 2, y + offsetof(rt::IntegerSlot, value));
        size_t overflow = 0;
        if (step.op == Method::minimum || step.op == Method::maximum) {
            emit({0x48, 0x39, 0xd1, 0x48, 0x0f});
            byte(step.op == Method::minimum ? 0x4f : 0x4c); // cmovg / cmovl rcx,rdx
            byte(0xca);
        } else {
            if (step.op == Method::mul)
                emit({0x48, 0x0f, 0xaf, 0xca});
            else if (step.op == Method::sub)
                emit({0x48, 0x29, 0xd1});
            else if (step.op == Method::add)
                emit({0x48, 0x01, 0xd1});
            else
                throw std::logic_error("unknown integer operation");
            overflow = branch(0x80);
        }
        if (step.temporary)
            store_integer(destination);
        else {
            if constexpr (host_call::sysv)
                emit({0x48, 0x89, 0xcf}); // mov rdi,rcx
            call("hp_materialize_integer");
        }
        auto done = branch(0);
        here(boxed);
        if (overflow)
            here(overflow);
        local(0x8d, host_call::registers[0], x);
        local(0x8d, host_call::registers[1], y);
        address(host_call::registers[2], op.target);
        address(host_call::registers[3], image.string(op.args[3].text));
        call("hp_slot_fallback");
        if (step.temporary)
            local(0x89, 0, destination);
        here(done);
    }
};
} // namespace hap::x64

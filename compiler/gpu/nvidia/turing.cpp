#include "gpu/nvidia/target.hpp"

#include <array>

namespace hap::gpu::nvidia {
namespace {
// Turing has 128-bit instructions. Control fields follow the operation
// and modifiers. Keep scoreboards explicit for variable-latency loads.
struct Schedule {
    uint32_t stall, yield = 0, write = 7, read = 7, wait = 0;
    uint32_t bits() const {
        return (stall | ((1 - yield) << 4) | (write << 5) | (read << 8) | (wait << 11)) << 9;
    }
};
struct Assembler {
    obj::Bytes text;
    uint32_t pc() const {
        return obj::checked(text.size());
    }
    void emit(uint16_t op, uint8_t dst, uint8_t src, uint32_t operand, uint32_t modifier, Schedule issue) {
        obj::put16(text, op);
        text.push_back(dst);
        text.push_back(src);
        obj::put32(text, operand);
        obj::put32(text, modifier);
        obj::put32(text, issue.bits());
    }
    void parameter(uint8_t dst, uint32_t offset, uint8_t stride = 5) {
        // IMAD.WIDE.U32 Rdst, R4, Rstride, c[0][base+offset].
        emit(0x7625, dst, 4, (0x160 + offset) << 6, 0x078e0000 | stride, {8, 1});
    }
    void stride(uint8_t dst, uint32_t offset) {
        emit(0x7a02, dst, 0, (0x160 + offset) << 6, 0xf00, {5, 1});
    }
    void arithmetic(Lane lane, Step step, uint8_t dst, uint8_t source, uint32_t operand, uint32_t wait) {
        const Schedule schedule{8, 1, 7, 7, wait};
        auto alu = [&](uint16_t opcode, uint32_t modifiers) {
            emit(opcode, dst, source, operand, modifiers, schedule);
        };
        const bool imm = step.other == constant;
        switch (step.op) {
        case Op::bit_and:
            return alu(imm ? 0x7812 : 0x7212, 0x078ec0ff);
        case Op::bit_or:
            return alu(imm ? 0x7812 : 0x7212, 0x078efcff);
        case Op::bit_xor:
            return alu(imm ? 0x7812 : 0x7212, 0x078e3cff);
        case Op::permute:
            return alu(0x7816, 0xff);
        case Op::add:
            return alu(imm ? 0x7810 : 0x7210, 0x07ffe0ff);
        case Op::reverse_subtract:
            return alu(imm ? 0x7810 : 0x7210, 0x07ffe1ff);
        case Op::multiply:
            return alu(imm ? 0x7824 : 0x7224, 0x078e02ff);
        case Op::minimum:
        case Op::maximum: {
            const auto select = step.op == Op::minimum ? 0x03800000u : 0x07800000u;
            return alu(imm ? 0x7817 : 0x7217, select | (signed_lane(lane) ? 0x200u : 0u));
        }
        case Op::absolute:
            return emit(0x7213, dst, 0, source, 0, schedule);
        case Op::fadd:
            return alu(imm ? 0x7421 : 0x7221, 0);
        case Op::fmul:
            return alu(imm ? 0x7820 : 0x7220, 0x00400000);
        case Op::freverse_subtract:
            return alu(imm ? 0x7421 : 0x7221, 0x100);
        }
        throw std::logic_error("unknown device instruction");
    }
};

// The graph is straight-line and small, so last use is exact. Reuse
// registers immediately and never spill a lane or its intermediates.
struct Registers {
    std::array<uint8_t, max_steps + first_result> location{};
    std::array<unsigned, max_steps + first_result> uses{};
    std::array<bool, 6 + 2 * first_result + max_steps> live{};
    uint32_t count;
    explicit Registers(const Map& map) {
        for (auto s : map.steps) {
            ++uses[s.source];
            if (s.other != constant)
                ++uses[s.other];
        }
        // Each input reuses the low half of its address register
        // pair. Both halves must be accounted for in the kernel header.
        for (Value i = 0; i < map.arity; ++i) {
            location[i] = static_cast<uint8_t>(6 + 2 * i);
            live[location[i]] = true;
        }
        count = device::turing::Layout{map.arity}.minimum_registers();
    }
    uint8_t take(Value value) {
        const auto reg = location[value];
        if (--uses[value] == 0)
            live[reg] = false;
        return reg;
    }
    uint8_t define(Value value) {
        for (uint8_t reg = 6; reg < live.size(); ++reg)
            if (!live[reg]) {
                live[reg] = true;
                if (reg >= count)
                    count = reg + 1u;
                return location[value] = reg;
            }
        throw std::logic_error("device expression exceeds register limit");
    }
};
} // namespace

bool supports(const Map& map) noexcept {
    if (map.arity > max_sources || !valid(map))
        return false;
    Registers regs(map);
    Value value = first_result;
    for (auto step : map.steps) {
        regs.take(step.source);
        if (step.other != constant)
            regs.take(step.other);
        if (regs.define(value++) >= register_limit)
            return false;
    }
    return regs.count <= register_limit;
}

Code turing(const Map& map) {
    if (!supports(map))
        throw std::logic_error("invalid device map");
    Assembler a;
    // One thread owns one lane. No thread touches data before the
    // unsigned bound. A zero input stride implements scalar extension.
    a.emit(0x7a02, 1, 0, 0x28 << 6, 0xf00, {2});          // MOV R1, c[0][0x28]
    a.emit(0x7919, 4, 0, 0, 0x2100, {4, 0, 0});           // S2R TID.X
    a.emit(0x7919, 3, 0, 0, 0x2500, {2, 0, 0});           // S2R CTAID.X
    a.emit(0x7211, 4, 3, 4, 0x078e38ff, {4, 1, 7, 7, 1}); // LEA R4, R3, R4, 7
    const device::turing::Layout layout{map.arity};
    const uint32_t length = layout.offset(layout.pointers());
    a.emit(0x7a0c, 0, 4, (0x160 + length) << 6, 0x03f06070, {12, 1}); // ISETP.LT.U32 P0
    const auto early = a.pc();
    a.emit(0x094d, 0, 0, 0, 0x03800000, {5}); // @!P0 EXIT
    const bool bytes = map.lane == Lane::byte;
    const uint32_t width = bytes ? 1u : 4u;
    const uint32_t size = bytes ? 0u : 4u << 9;
    Registers regs(map);
    uint32_t wait = 0;
    for (Value i = 0; i < map.arity; ++i) {
        const auto reg = regs.location[i];
        // Give every input an independent scoreboard. The first
        // arithmetic instruction consumes all the load dependencies.
        const uint32_t barrier = 1u + i;
        if (map.arity > 1)
            a.stride(5, length + 4u * (i + 1u));
        else
            a.emit(0x7802, 5, 0, width, 0xf00, {5, 1});
        a.parameter(reg, i ? 8 * (i + 1u) : 0);
        a.emit(0x7381, reg, reg, 0, 0x001ee100 | size, {1, 0, barrier});
        wait |= 1u << barrier;
    }
    if (map.arity > 1)
        a.emit(0x7802, 5, 0, width, 0xf00, {5, 1});
    a.parameter(4, 8);
    Value index = first_result;
    uint8_t result{};
    for (auto step : map.steps) {
        auto source = regs.take(step.source);
        auto operand = step.other == constant ? step.immediate : regs.take(step.other);
        result = regs.define(index++);
        a.arithmetic(map.lane, step, result, source, operand, wait);
        wait = 0;
    }
    a.emit(0x7386, 0, 4, result, 0x0010e900 - (bytes ? 0x800u : 0u), {1}); // STG.E
    const auto exit = a.pc();
    a.emit(0x794d, 0, 0, 0, 0x03800000, {5});
    a.emit(0x7947, 0, 0, 0xfffffff0, 0x0383ffff, {0, 1}); // terminal BRA
    while (a.pc() % 128)
        a.emit(0x7918, 0, 0, 0, 0, {0, 1});
    return {std::move(a.text), early, exit, regs.count, map.arity};
}
} // namespace hap::gpu::nvidia

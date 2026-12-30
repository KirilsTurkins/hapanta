#include "gpu/intel/target.hpp"

#include <array>

namespace hap::gpu::intel {
namespace {
// Gen12LP EU, uncompressed SIMD8. Each lane is a 32-bit value in one
// 32-byte GRF. Reserve the low registers for dispatch and addressing.
// Each SSA definition owns a fresh register. The verifier caps the map
// well below the 128-GRF execution environment.
constexpr uint32_t first = 16, scratch = 9, temp = 10, extra = 11;
static_assert(first + first_result + max_steps < 127);
enum Opcode : uint32_t {
    add = 0x40,
    mul = 0x41,
    select = 0x62,
    bit_and = 0x65,
    bit_or = 0x66,
    bit_xor = 0x67,
    shr = 0x68,
    shl = 0x69
};
enum Type : uint32_t { word = 1, dword = 2, sdword = 6, real = 10 };

struct Assembler {
    obj::Bytes text;
    void emit(uint32_t control, uint32_t dst, uint32_t x, uint32_t y) {
        obj::put32(text, control);
        obj::put32(text, dst);
        obj::put32(text, x);
        obj::put32(text, y);
    }
    static uint32_t vector(uint32_t reg) {
        return 0x00460005 | (reg << 8); // GRF <8,8,1>
    }
    // A one-instruction register distance serializes dependent ALU
    // results. Loads and stores use explicit software scoreboard IDs.
    void op(Opcode code, uint32_t dst, uint32_t source, uint32_t other, bool imm, Type type = dword,
            uint32_t condition = 0) {
        emit(0x00030100 | code, (dst << 24) | 0x50000 | (imm ? 0x8000 : 0) | (type << 8) | (type << 4),
             (condition << 28) | (type << 24) | vector(source), imm ? other : vector(other));
    }
    void product(uint32_t dst, uint32_t x, uint32_t y, bool imm) {
        // Use the native 32 x 16 instruction and combine the two halves.
        // Intermediates are low words. The graph has already proved
        // that the result fits its signed or unsigned lane.
        auto half = [&](uint32_t result, uint32_t shift) {
            uint32_t argument =
                imm ? ((y >> shift) & 0xffffu) * 65537u : (0x00560006 | (y << 8) | shift); // <16,8,2>.uw
            emit(0x00030100 | mul, (result << 24) | 0x50220 | (imm ? 0x8000 : 0), (word << 24) | vector(x),
                 argument);
        };
        if (imm && y <= 65535)
            return half(dst, 0);
        half(scratch, 16);
        op(shl, temp, scratch, 16, true);
        half(extra, 0);
        op(add, dst, extra, temp, false);
    }
    void permute(uint32_t dst, uint32_t source, uint32_t indices) {
        // Channels with the same displacement share one shift and mask.
        std::array<uint32_t, 7> masks{};
        for (unsigned i = 0; i != 4; ++i) {
            const auto from = (indices >> (i * 4)) & 3;
            masks[3 + i - from] |= 255u << (i * 8);
        }
        bool initial = true;
        for (unsigned i = 0; i < masks.size(); ++i) {
            if (!masks[i])
                continue;
            if (i != 3)
                op(i < 3 ? shr : shl, scratch, source, (i < 3 ? 3 - i : i - 3) * 8, true);
            op(bit_and, initial ? dst : temp, i == 3 ? source : scratch, masks[i], true);
            if (!initial)
                op(bit_or, dst, dst, temp, false);
            initial = false;
        }
    }
    void arithmetic(Lane lane, uint32_t dst, Step step) {
        const auto x = first + step.source;
        const bool imm = step.other == constant;
        const auto y = imm ? step.immediate : first + step.other;
        switch (step.op) {
        case Op::bit_and:
            return op(bit_and, dst, x, y, imm);
        case Op::bit_or:
            return op(bit_or, dst, x, y, imm);
        case Op::bit_xor:
            return op(bit_xor, dst, x, y, imm);
        case Op::permute:
            return permute(dst, x, y);
        case Op::add:
            return op(add, dst, x, y, imm);
        case Op::multiply:
            return product(dst, x, y, imm);
        case Op::reverse_subtract:
            op(bit_xor, scratch, x, UINT32_MAX, true);
            op(add, temp, scratch, 1, true);
            return op(add, dst, temp, y, imm);
        case Op::minimum:
        case Op::maximum:
            // SEL.l chooses the smaller, SEL.ge the larger operand.
            return op(select, dst, x, y, imm, signed_lane(lane) ? sdword : dword,
                      step.op == Op::minimum ? 5 : 4);
        case Op::absolute:
            op(bit_xor, scratch, x, UINT32_MAX, true);
            op(add, temp, scratch, 1, true);
            return op(select, dst, x, temp, false, sdword, 4);
        case Op::fadd:
            return op(add, dst, x, y, imm, real);
        case Op::fmul:
            return op(mul, dst, x, y, imm, real);
        case Op::freverse_subtract:
            op(bit_xor, scratch, x, 0x80000000u, true);
            return op(add, dst, scratch, y, imm, real);
        }
        throw std::logic_error("unknown Xe-LP operation");
    }
    void load(uint32_t bti, uint32_t dst, bool bytes) {
        const auto port = bytes ? 0xa0000000 : 0xcc000000;
        emit(0x00039031, 0x0c0c0000, port | (bti << 17) | 0x080c, bytes ? 0x00400000 : 0x001a0000);
        emit(0x00032061, (dst << 24) | 0x50220, vector(12), 0); // wait for read
        if (bytes)
            op(bit_and, dst, dst, 255, true);
    }
    void store(uint32_t src, bool bytes) {
        // Hardware-bounded output surface at binding table index one.
        emit(0x00039131, 0, bytes ? 0xa002080c : 0xcc02080c, (bytes ? 0x00c0000c : 0x009a000c) | (src << 8));
        emit(0x80034231, 0x0b0c0000, 0xa000020c, 0x02780000); // dataport fence
        emit(0x80032261, 0x00010220, vector(11), 0);          // fence response
    }
};
} // namespace

obj::Bytes xe_lp(const Map& map) {
    if (!valid(map))
        throw std::logic_error("invalid Xe-LP device map");
    Assembler a;
    const bool bytes = map.lane == Lane::byte;
    a.emit(0x80030061, 0x02050220, 0x00100004, 0); // preserve dispatch header
    if (map.lane == Lane::real)
        a.emit(0x80000166, 0x80018220, 0x01008000, 0x04c004c0); // retain denormals
    // group.x * 8 + local_id.x. The adapter supplies a padded final
    // group in its private buffers. No lane can address a host pointer.
    a.emit(0x80000169, 0x03058220, 0x02000024, 3);
    a.emit(0x00030061, 0x05050120, 0x00460105, 0);
    a.emit(0x00030140, 0x06050220, 0x02460505, 0x00000304);
    a.op(shl, 8, 6, bytes ? 0 : 2, true);
    // Binding table entry one is reserved for output.
    for (uint32_t i = 0; i < map.arity; ++i)
        a.load(i ? i + 1 : 0, first + i, bytes);
    uint32_t reg = first + first_result;
    for (auto step : map.steps)
        a.arithmetic(map.lane, reg++, step);
    a.store(reg - 1, bytes);
    a.emit(0x80030061, 0x7f050220, 0x00100204, 0); // header in high GRF for EOT
    a.emit(0x80040061, 0x20014aa0, 0, 0);          // clear accumulator
    a.emit(0x80000131, 4, 0x70207f0c, 0);          // thread spawner, end of thread
    a.emit(0x60, 0, 0, 0);
    a.text.resize((a.text.size() + 128 + 63) & ~size_t{63});
    return std::move(a.text);
}
} // namespace hap::gpu::intel

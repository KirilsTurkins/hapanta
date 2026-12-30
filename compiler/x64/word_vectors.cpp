#include "x64/word_vectors.hpp"
#include "x64/word_plan.hpp"

#include <bit>

namespace hap::x64 {
using words::V;
using words::Plan;
using words::Lane;

void WordVectors::stride(unsigned offset, bool left) {
    // The extra two arguments are the input strides. A scalar uses zero.
    // The Windows home area holds the scaled versions for full blocks.
    auto disp = frame_space + offset;
    byte(0x48);
    byte(0x03);
    modrm(left ? 1 : 2, Memory::stack(disp));
}

void WordVectors::read_lanes(unsigned dst, unsigned width, bool left, bool two) {
    Memory source{left ? 1u : 2u, -1, 0, 0, {}};
    size_t scalar_input = 0;
    if (two) {
        emit({0x48, 0x83});
        modrm(7, Memory::stack(frame_space + (left ? 40 : 48)));
        byte(0);
        scalar_input = branch(0x84);
    }
    memop(0x6f, 2, dst, 0, source);
    if (!two)
        return;
    auto done = branch(0);
    here(scalar_input);
    prefix(1, 0, &source, 2, false, dst);
    byte(width == 8 ? 0x59 : width == 4 ? 0x58 : width == 2 ? 0x79 : 0x78);
    modrm(dst, source);
    here(done);
}

void WordVectors::store_lanes(unsigned src, unsigned width, unsigned output) {
    Memory dest{8, 10, unsigned(std::countr_zero(output)), 0, {}};
    if (width == output) {
        memop(0x7f, 2, src, 0, dest);
        return;
    }
    // Compact the low byte of each word. Labels and flags always fit.
    // No persistent vector register may be clobbered across iterations.
    obj::Bytes select(32, 0x80);
    for (unsigned i = 0; i < 16 / width; ++i)
        select[i] = select[i + 16] = uint8_t(i * width);
    auto table = Memory::constant(image.constant(select, 32));
    const auto lo = scratch, hi = scratch + 1;
    prefix(1, src, &table, 2, false, lo);
    byte(0x00);
    modrm(lo, table); // vpshufb
    prefix(1, 0, nullptr, 3, false, lo, hi);
    byte(0x39);
    byte(0xc0 | ((lo & 7) << 3) | (hi & 7));
    byte(1); // vextracti128
    wide = false;
    regop(width == 8 ? 0x61 : width == 4 ? 0x62 : 0x6c, 1, lo, lo, hi);
    if (width == 2)
        memop(0x7f, 2, lo, 0, dest);
    else
        memop(width == 4 ? 0xd6 : 0x7e, 1, lo, 0, dest);
    wide = true;
}

void WordVectors::blocks(const words::Plan& p, unsigned output, bool two, bool advance_left) {
    const auto width = p.width, lanes = 32 / width;
    scratch = p.scratch;
    if (two)
        for (unsigned offset : {40u, 48u}) {
            emit({0x48, 0x8b});
            modrm(0, Memory::stack(frame_space + offset));
            emit({0x48, 0xc1, 0xe0});
            byte(unsigned(std::countr_zero(lanes)));
            emit({0x48, 0x89});
            modrm(0, Memory::stack(frame_space + offset - 32));
        }
    auto constant = [&](const Lane& item) {
        const auto bits = item.op.bits;
        const auto reg = item.reg;
        if (!bits) {
            regop(0xef, 1, reg, reg, reg);
            return;
        }
        if (bits == p.full) {
            regop(0x74, 1, reg, reg, reg);
            return;
        }
        obj::Bytes data(32);
        for (unsigned i = 0; i < 32; ++i)
            data[i] = uint8_t(bits >> (8 * (i % width)));
        memop(0x6f, 2, reg, 0, Memory::constant(image.constant(data, 32)));
    };
    for (const auto& item : p.code)
        if (item.hoisted)
            constant(item);
    const auto top = bytes.size();
    for (size_t i = 1; i < p.code.size(); ++i) {
        const auto& item = p.code[i];
        if (item.hoisted || item.reg == 16)
            continue;
        const auto& op = item.op;
        const auto dst = item.reg, a = p.code[op.a].reg, b = p.code[op.b].reg;
        auto extra = [&](unsigned opcode, unsigned map) {
            prefix(1, a, nullptr, map, false, dst, b);
            byte(opcode);
            byte(0xc0 | ((dst & 7) << 3) | (b & 7));
        };
        switch (op.op) {
        case V::left:
        case V::right:
            read_lanes(dst, width, op.op == V::left, two);
            break;
        case V::literal:
            constant(item);
            break;
        case V::band:
            regop(0xdb, 1, dst, a, b);
            break;
        case V::bandnot:
            regop(0xdf, 1, dst, a, b);
            break;
        case V::bor:
            regop(0xeb, 1, dst, a, b);
            break;
        case V::bxor:
            regop(0xef, 1, dst, a, b);
            break;
        case V::add:
            regop(width == 8 ? 0xd4 : 0xfc + unsigned(std::countr_zero(width)), 1, dst, a, b);
            break;
        case V::sub:
            regop(0xf8 + unsigned(std::countr_zero(width)), 1, dst, a, b);
            break;
        case V::equal:
            if (width == 8)
                extra(0x29, 2);
            else
                regop(0x74 + unsigned(std::countr_zero(width)), 1, dst, a, b);
            break;
        case V::greater:
            if (width == 8)
                extra(0x37, 2);
            else
                regop(0x64 + unsigned(std::countr_zero(width)), 1, dst, a, b);
            break;
        case V::blend:
            extra(0x4c, 3);
            byte(p.code[op.c].reg << 4);
            break;
        }
    }
    size_t retry = 0;
    if (p.fault) {
        const auto mask = p.code[p.fault].reg;
        prefix(1, 0, nullptr, 2, false, mask, mask);
        byte(0x17);
        byte(0xc0 | ((mask & 7) << 3) | (mask & 7)); // vptest
        retry = branch(0x85);
    }
    store_lanes(p.code[p.result].reg, width, output);
    if (two) {
        stride(8, true);
        stride(16, false);
    } else {
        emit({0x48, 0x83});
        byte(advance_left ? 0xc1 : 0xc2);
        byte(32);
    }
    emit({0x49, 0x83, 0xc2});
    byte(lanes); // r10 += lanes
    emit({0x49, 0x8d, 0x42});
    byte(lanes);              // rax = r10 + lanes
    emit({0x4c, 0x39, 0xc8}); // cmp rax,r9
    resolve(branch(0x86), top);
    if (p.fault)
        here(retry);
}

bool WordVectors::vector_words(const ir::Recurrence& k, size_t begin) {
    const auto width = word_width(k.shape.input);
    const auto output = word_width(k.shape.output);
    const auto lanes = 32 / width;
    const bool two = k.shape.state != Scalar::none;
    Plan p(width), left_zero(width), right_zero(width);
    if (!p.prepare(k))
        return false;
    auto live = p.live;
    auto profitable = [&](Plan& version, V fixed) {
        if (!two || p.cost < 6 || !version.prepare(k, fixed) || version.cost + 5 > p.cost ||
            version.cost * 4 >= p.cost * 3)
            return false;
        live = std::max(live, version.live);
        return true;
    };
    const bool left = profitable(left_zero, V::left);
    const bool right = profitable(right_zero, V::right);
    zero_broadcast = left || right;

    vex = true;
    if (live > 6) {
        frame_space = (live - 6) * 16 + 8;
        adjust(frame_space, true);
        allocation_end = uint8_t(bytes.size() - begin);
        for (unsigned reg = 6; reg < live; ++reg) {
            const auto offset = (reg - 6) * 16;
            memop(0x7f, 2, reg, 0, Memory::stack(offset));
            saves.push_back({reg, unsigned(bytes.size() - begin), offset});
        }
    }
    wide = true;
    emit({0x45, 0x31, 0xd2, 0x49, 0x83, 0xf9});
    byte(lanes);
    auto tail = branch(0x82);

    // A nonempty vector with one scalar operand has a contiguous other
    // operand. Only specialize when both the stride and all raw bits are
    // zero. In particular -0.0 must stay on the general path.
    std::vector<size_t> exits;
    auto specialize = [&](const Plan& version, bool fixed_left) {
        emit({0x48, 0x83});
        modrm(7, Memory::stack(frame_space + (fixed_left ? 40 : 48)));
        byte(0);
        auto varying = branch(0x85);
        if (width == 2)
            byte(0x66);
        if (width == 8)
            byte(0x48);
        byte(width == 1 ? 0x80 : 0x83);
        byte(fixed_left ? 0x39 : 0x3a);
        byte(0);
        auto nonzero = branch(0x85);
        blocks(version, output, false, !fixed_left);
        exits.push_back(branch(0));
        here(nonzero);
        here(varying);
    };
    if (right)
        specialize(right_zero, false);
    if (left)
        specialize(left_zero, true);
    blocks(p, output, two, false);
    for (auto jump : exits)
        here(jump);
    emit({0xc5, 0xf8, 0x77});
    here(tail);
    wide = vex = false;
    return true;
}

void WordVectors::end_words(const std::string& symbol, size_t begin) {
    for (auto it = saves.rbegin(); it != saves.rend(); ++it)
        memop(0x6f, 2, it->reg, 0, Memory::stack(it->offset));
    if (frame_space)
        adjust(frame_space, false);
    byte(0xc3);
    finish();
    if (frame_space)
        image.frame(symbol, bytes.size() - begin, allocation_end, frame_space, saves);
}
} // namespace hap::x64

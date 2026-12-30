#pragma once
#include "x64/loops/min_plus.hpp"

namespace hap::x64::loops {
class Series : public MinPlus {
  protected:
    explicit Series(obj::Image& os) : MinPlus(os) {}
    void sum64(unsigned v, Reg dest) {
        instruction(3, 0x19, false, v, 0, 1);
        byte(1);
        wide = false;
        regop(0xd4, 1, v, v, 1);
        regop(0x73, 1, 3, 1, v);
        byte(8);
        regop(0xd4, 1, v, v, 1);
        instruction(1, 0x7e, true, v, 0, dest);
        wide = true;
    }
    void byte_at(Reg dst, Reg base, Reg index = none, int32_t offset = 0) {
        rex(false, dst, base, index);
        emit({0x0f, 0xb6});
        address(dst, base, offset, index);
    }

    // j represents 2*j+1. Counting the first slot in place of 2 lets
    // us subtract one for each marked odd composite, including n.
    void marks() {
        cmp(r8, 3);
        auto empty = branch(0x82);
        shift(r8, 5, 1);
        mov(r9, r8);
        imm(r11, 3);
        auto prime = bytes.size();
        mov(ax, r11);
        rex(true, ax, r11);
        emit({0x0f, 0xaf, 0xc3});
        shift(ax, 5, 1);
        rr(0x39, ax, r8);
        auto crossed = branch(0x83);
        mov(cx, r11);
        shift(cx, 5, 1);
        byte_at(dx, r10, cx);
        rr(0x85, dx, dx);
        auto skip = branch(0x85);
        auto multiple = bytes.size();
        operand(0xc6, ax, r10, 0, ax);
        byte(1);
        rr(0x01, ax, r11);
        rr(0x39, ax, r8);
        resolve(branch(0x82), multiple);
        here(skip);
        add(r11, 2);
        resolve(branch(0), prime);
        here(crossed);
        if (vex) {
            cmp(r8, 32);
            auto few = branch(0x82);
            wide = true;
            regop(0xef, 1, 2, 2, 2);
            regop(0xef, 1, 4, 4, 4);
            auto batch = bytes.size();
            sub(r8, 32);
            memop(0xf6, 1, 3, 2, {r10, r8, 0, 0, {}});
            regop(0xd4, 1, 4, 4, 3);
            cmp(r8, 32);
            resolve(branch(0x83), batch);
            sum64(4, ax);
            rr(0x29, r9, ax);
            wide = false;
            here(few);
        }
        rr(0x85, r8, r8);
        auto done = branch(0x84);
        auto tail = bytes.size();
        byte_at(ax, r10, r8, -1);
        rr(0x29, r9, ax);
        sub(r8, 1);
        resolve(branch(0x85), tail);
        here(done);
        here(empty);
    }

    void cell(Reg out, Reg start, Reg i, int32_t offset = 0) {
        if (vex) {
            rex(false, out, start, i);
            emit({0x0f, 0xb7});
            address(out, start, offset, i, 1);
        } else
            load32(out, start, offset, i, 2);
    }
    // A row starts at zero and is nondecreasing. Taking a prefix of
    // zeros leaves the old prefix unchanged. Each positive increment
    // can contribute at most once to any path through the recurrence.
    void shifts(const ir::Aggregate& q, int32_t other, int32_t third) {
        equal_extent(r8, other);
        imm(dx, q.width);
        equal_extent(dx, third);
        load(r12, ports, third);
        load(r11, ports, other);
        zero(r13);
        rr(0x85, r8, r8);
        auto empty = branch(0x84);
        auto item = bytes.size();
        load32(dx, r10, 0, r9, 2);
        cmp(dx, int32_t(q.width));
        reject(0x87);
        load32(cx, r11, 0, r9, 2);
        rr(0x85, cx, cx, false);
        auto skip = branch(0x8e);
        rr(0x01, r13, cx);
        cmp(r13, vex ? UINT16_MAX : INT32_MAX);
        reject(0x87);
        imm(ax, q.width);
        rr(0x29, ax, dx);
        lea(bx, r12, 0, dx, vex ? 1u : 2u);
        if (vex) {
            // Descend in tiles. Both sources of a tile precede its
            // write even if the shift is smaller than the lane count.
            cmp(ax, 16);
            auto few = branch(0x82);
            regop(0x6e, 1, 2, 0, cx);
            wide = true;
            instruction(2, 0x79, false, 2, 0, 2);
            auto tile = bytes.size();
            sub(ax, 16);
            memop(0xfd, 1, 3, 2, {r12, ax, 1, 0, {}});
            Pack::load(4, {bx, ax, 1, 0, {}});
            instruction(2, 0x3e, false, 3, 3, 4);
            Pack::store(3, {bx, ax, 1, 0, {}});
            cmp(ax, 16);
            resolve(branch(0x83), tile);
            wide = false;
            here(few);
        }
        rr(0x85, ax, ax);
        auto finished = branch(0x84);
        auto tail = bytes.size();
        sub(ax, 1);
        cell(si, r12, ax);
        cell(di, bx, ax);
        rr(0x01, si, cx, false);
        rr(0x39, si, di, false);
        select32(2, si, di);
        if (vex)
            byte(0x66);
        operand(0x89, si, bx, 0, ax, vex ? 1u : 2u);
        rr(0x85, ax, ax);
        resolve(branch(0x85), tail);
        here(finished);
        here(skip);
        add(r9, 1);
        rr(0x39, r9, r8);
        resolve(branch(0x82), item);
        here(empty);
        cell(r9, r12, none, int32_t(q.bias) * (vex ? 2 : 4));
    }
    // With at most 2^21 pairs and integral magnitudes below 2^16,
    // the sum of absolute products is strictly below 2^53. Test the
    // premise in the same pass, before exposing a reordered sum.
    void product(int32_t other) {
        if (!vex) {
            reject(0);
            return;
        }
        equal_extent(r8, other);
        cmp(r8, 1 << 21);
        reject(0x87);
        mov(ax, r8);
        arithmetic(4, ax, 3);
        reject(0x85);
        rr(0x85, r8, r8);
        reject(0x84);
        load(r11, ports, other);
        wide = true;
        constant(7, [](unsigned i) { return (i & 1) ? 0x7fffffffu : UINT32_MAX; });
        constant(8, [](unsigned i) { return uint32_t(std::bit_cast<uint64_t>(65535.) >> (32 * (i & 1))); });
        regop(0x76, 1, 6, 6, 6);
        for (auto v : {4u, 5u})
            regop(0xef, 1, v, v, v);
        auto tile = bytes.size();
        sub(r8, 4);
        Pack::load(0, {r10, r8, 3, 0, {}});
        Pack::load(1, {r11, r8, 3, 0, {}});
        for (unsigned j = 0; j < 2; ++j) {
            instruction(3, 0x09, false, 2, 0, j);
            byte(8);
            regop(0xc2, 1, 2, j, 2);
            byte(0);
            regop(0xdb, 1, 6, 6, 2);
            regop(0x54, 1, 2, 7, j);
            regop(0x5f, 1, 5, 5, 2);
        }
        regop(0x59, 1, 0, 0, 1);
        regop(0x58, 1, 4, 4, 0);
        rr(0x85, r8, r8);
        resolve(branch(0x85), tile);
        regop(0xc2, 1, 2, 5, 8);
        byte(2);
        regop(0xdb, 1, 6, 6, 2);
        regop(0x50, 1, ax, 0, 6);
        cmp(ax, 15);
        reject(0x85);
        instruction(3, 0x19, false, 4, 0, 1);
        byte(1);
        wide = false;
        regop(0x58, 1, 4, 4, 1);
        regop(0x73, 1, 3, 1, 4);
        byte(8);
        regop(0x58, 1, 4, 4, 1);
        prefix(3, 0, nullptr, 1, true, r9, 4);
        emit({0x2c, 0xcc});
        // Conversion to exact integers distinguishes negative zero.
        // Re-evaluate zero in source order to preserve this distinction.
        rr(0x85, r9, r9);
        reject(0x84);
    }
};
} // namespace hap::x64::loops

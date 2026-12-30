#pragma once
#include "x64/loops/indirect.hpp"

namespace hap::x64::loops {
class Tiles : public Indirect {
    void multiply(Reg lhs, Reg rhs) {
        rex(true, lhs, rhs);
        emit({0x0f, 0xaf});
        byte(0xc0 + ((lhs & 7) << 3) + (rhs & 7));
    }
    void extent(Reg n, Reg descriptor, int32_t offset) {
        load(n, descriptor, offset);
        cmp(n, INT32_MAX);
        reject(0x87);
    }
    // A tile is contiguous in the source and pitched at the destination.
    // Validate the last reachable byte of each rectangle before using
    // either pointer. Dimensions are nonnegative signed 32-bit values.
    void rectangle(int32_t output, int32_t geometry) {
        imm(cx, 5);
        equal_extent(cx, geometry);
        load(ax, ports, geometry);
        extent(cx, ax, 0);
        extent(r11, ax, 8);
        extent(r12, ax, 16);
        extent(r13, ax, 24);
        extent(bp, ax, 32);
        for (auto dimension : {r11, r12}) {
            cmp(dimension, 2);
            reject(0x82);
        }
        mov(dx, r11);
        multiply(dx, r12);
        rr(0x01, dx, cx);
        rr(0x39, dx, r8);
        reject(0x87);
        rr(0x01, r10, cx);

        mov(r8, r11);
        shift(r8, 5, 1);
        shift(r12, 5, 1);
        rr(0x39, bp, r8);
        reject(0x82);
        lea(dx, r12, -1);
        multiply(dx, bp);
        rr(0x01, dx, r13);
        rr(0x01, dx, r8);
        operand(0x3b, dx, ports, output + 8, none, 0, true);
        reject(0x87);
        operand(0x03, r13, ports, output, none, 0, true);

        mov(di, r8);
        multiply(di, r12);
        cmp(di, INT32_MAX / 1020);
        reject(0x87);
    }

    void pixel(Reg out, Reg row, int32_t offset) {
        rex(false, out, row, ax);
        emit({0x0f, 0xb6});
        address(out, row, offset, ax, 1);
    }

    void start_row() {
        lea(si, bx, 0, r11);
        zero(ax);
    }
    void next_row(size_t pos) {
        lea(bx, bx, 0, r11, 1);
        sub(cx, 1);
        resolve(branch(0x85), pos);
    }
    // The total of nonoverlapping blocks equals the total of their
    // covered input. Count only complete pairs of rows and columns.
    void total() {
        mov(bx, r10);
        mov(cx, r12);
        if (vex) {
            wide = true;
            regop(0xef, 1, 2, 2, 2);
            regop(0xef, 1, 4, 4, 4);
        }
        auto row = bytes.size();
        start_row();
        if (vex) {
            auto sum = bytes.size();
            lea(dx, ax, 16);
            rr(0x39, dx, r8);
            auto few = branch(0x87);
            memop(0xf6, 1, 5, 2, {bx, ax, 1, 0, {}});
            memop(0xf6, 1, 6, 2, {si, ax, 1, 0, {}});
            regop(0xd4, 1, 5, 5, 6);
            regop(0xd4, 1, 4, 4, 5);
            mov(ax, dx);
            resolve(branch(0), sum);
            here(few);
        }
        rr(0x39, ax, r8);
        auto complete = branch(0x83);
        auto tail = bytes.size();
        for (auto p : {bx, si})
            for (int d : {0, 1}) {
                pixel(dx, p, d);
                rr(0x01, r9, dx);
            }
        add(ax, 1);
        rr(0x39, ax, r8);
        resolve(branch(0x82), tail);
        here(complete);
        next_row(row);
        if (vex) {
            sum64(4, dx);
            rr(0x01, r9, dx);
            wide = false;
        }
        lea(ax, r9, -1, di);
        zero(dx);
        emit({0x48, 0xf7, 0xf7});
        mov(r9, ax);
    }
    void pack(unsigned ink) {
        lea(dx, r9, -1);
        regop(0x6e, 1, 2, 0, dx);
        wide = true;
        instruction(2, 0x79, false, 2, 0, 2);
        constant(3, [](unsigned) { return 0x01010101u; });
        if (ink != 255)
            constant(4, [&](unsigned) { return 0x01010101u * ink; });
    }
    void packed_blocks(unsigned ink) {
        auto span = bytes.size();
        lea(dx, ax, 32);
        rr(0x39, dx, r8);
        auto few = branch(0x87);
        for (unsigned j = 0; j < 2; ++j) {
            auto v = 5 + j;
            Pack::load(v, {bx, ax, 1, j * 32, {}});
            Pack::load(7, {si, ax, 1, j * 32, {}});
            instruction(2, 0x04, false, v, v, 3);
            instruction(2, 0x04, false, 7, 7, 3);
            regop(0xfd, 1, v, v, 7);
            regop(0x65, 1, v, v, 2);
        }
        // Pack the two masks to bytes and restore the order of the
        // middle two eight-byte groups across the 128-bit lane split.
        regop(0x63, 1, 5, 5, 6);
        instruction(3, 0x00, true, 5, 0, 5);
        byte(0xd8);
        if (ink != 255)
            regop(0xdb, 1, 5, 5, 4);
        Pack::store(5, {r13, ax, 0, 0, {}});
        mov(ax, dx);
        resolve(branch(0), span);
        here(few);
    }

  protected:
    explicit Tiles(obj::Image& os) : Indirect(os) {}
    void block_mean(int32_t output, int32_t geometry, unsigned ink) {
        rectangle(output, geometry);
        total();
        if (vex)
            pack(ink);
        mov(cx, r12);
        mov(bx, r10);
        auto row = bytes.size();
        start_row();
        if (vex)
            packed_blocks(ink);
        rr(0x39, ax, r8);
        auto complete = branch(0x83);
        auto tail = bytes.size();
        pixel(dx, bx, 0);
        pixel(di, bx, 1);
        rr(0x01, dx, di, false);
        for (int d : {0, 1}) {
            pixel(di, si, d);
            rr(0x01, dx, di, false);
        }
        rr(0x39, dx, r9);
        rr(0x19, dx, dx, false);
        invert(dx);
        arithmetic(4, dx, int32_t(ink));
        operand(0x88, dx, r13, 0, ax);
        add(ax, 1);
        rr(0x39, ax, r8);
        resolve(branch(0x82), tail);
        here(complete);
        rr(0x01, r13, bp);
        next_row(row);
        wide = false;
    }
};
} // namespace hap::x64::loops

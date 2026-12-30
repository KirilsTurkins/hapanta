#pragma once
#include "ir/aggregate.hpp"
#include "x64/loops/algorithms.hpp"
#include <bit>
#include <cstddef>

namespace hap::x64::loops {
class Scans : public Algorithms {
  protected:
    void select32(uint8_t condition, Reg dst, Reg src) {
        rex(false, dst, src);
        byte(0x0f);
        byte(0x40 + (condition & 15));
        byte(0xc0 + ((dst & 7) << 3) + (src & 7));
    }
    void shuffle(unsigned dst, unsigned src, uint8_t table) {
        regop(0x70, 1, dst, 0, src);
        byte(table);
    }
    void halves(unsigned dst, unsigned src, uint8_t table) {
        instruction(3, 0x46, false, dst, src, src);
        byte(table);
    }
    void extract(Reg dst, unsigned v) {
        wide = false;
        regop(0x7e, 1, v, 0, dst);
        wide = true;
    }
    void horizontal32(Reg dst, unsigned v, unsigned op) {
        instruction(3, 0x19, false, v, 0, 1);
        byte(1);
        wide = false;
        auto combine = [&] {
            if (op == 0x3d || op == 0x3f)
                instruction(2, op, false, v, v, 1);
            else
                regop(op, 1, v, v, 1);
        };
        combine();
        for (unsigned n : {8u, 4u}) {
            regop(0x73, 1, 3, 1, v);
            byte(n);
            combine();
        }
        extract(dst, v);
    }
    void bound(unsigned bits, Reg count, unsigned factor = 1) {
        horizontal32(dx, bits, 0xeb);
        rex(true, dx, count);
        emit({0x0f, 0xaf});
        byte(0xc0 + ((dx & 7) << 3) + (count & 7));
        cmp(dx, int32_t(INT32_MAX / std::max(factor, 1u)));
        reject(0x87);
    }
    void magnitude(unsigned bits, unsigned src) {
        instruction(2, 0x1e, false, 1, 0, src);
        regop(0xeb, 1, bits, bits, 1);
    }
    void prefix_eight() {
        // Inclusive prefix in each half, then route the low half's
        // total across the lane boundary. Compute the next carry
        // independently from the threshold or extremum consumer.
        for (unsigned n : {4u, 8u}) {
            regop(0x73, 1, 7, 1, 0);
            byte(n);
            regop(0xfe, 1, 0, 0, 1);
        }
        shuffle(1, 0, 255);
        halves(2, 1, 0x08);
        regop(0xfe, 1, 0, 0, 2);
        halves(2, 1, 1);
        regop(0xfe, 1, 1, 1, 2);
        regop(0xfe, 1, 0, 0, 4);
        regop(0xfe, 1, 4, 4, 1);
    }
    void packed_prefix(bool rise, uint32_t limit) {
        wide = true;
        for (auto v : {4u, 5u, 6u, 7u})
            regop(0xef, 1, v, v, v);
        if (rise) {
            constant(8, [](unsigned i) { return std::min(i, 3u); });
            constant(9, [](unsigned) { return 7u; });
        } else
            constant(8, [&](unsigned) { return limit; });
        mov(dx, r8);
        arithmetic(4, dx, -8);
        auto top = bytes.size();
        Pack::load(0, {r10, r11, 2, 0, {}});
        magnitude(7, 0);
        prefix_eight();
        if (rise) {
            // Include the initial zero and the previous tile's minimum.
            shuffle(1, 0, 0x90);
            instruction(2, 0x39, false, 2, 0, 1);
            shuffle(1, 2, 0x40);
            instruction(2, 0x39, false, 2, 2, 1);
            instruction(2, 0x36, false, 1, 8, 2);
            instruction(2, 0x39, false, 2, 2, 1);
            instruction(2, 0x36, false, 1, 9, 2);
            instruction(2, 0x39, false, 2, 2, 6);
            instruction(2, 0x39, false, 6, 6, 1);
            regop(0xfa, 1, 0, 0, 2);
            instruction(2, 0x3d, false, 5, 5, 0);
        } else {
            regop(0x66, 1, 0, 0, 8);
            regop(0xfa, 1, 5, 5, 0);
        }
        add(r11, 8);
        rr(0x39, r11, dx);
        resolve(branch(0x82), top);
        // The largest possible sum of absolute input values bounds
        // every source prefix, prefix difference, and rearranged sum.
        bound(7, r8);
        extract(ax, 4);
        if (rise)
            extract(cx, 6);
        horizontal32(r9, 5, rise ? 0x3d : 0xfe);
        wide = false;
    }

    explicit Scans(obj::Image& os) : Algorithms(os) {}
    void scan(const ir::Aggregate& q) {
        const bool rise = q.kind == ir::Aggregate::Kind::rise;
        zero(ax);
        zero(cx);
        zero(r11);
        if (vex) {
            cmp(r8, 8);
            auto few = branch(0x82);
            packed_prefix(rise, q.width);
            here(few);
        }
        rr(0x39, r11, r8);
        auto done = branch(0x83);
        auto tail = bytes.size();
        operand(0x03, ax, r10, 0, r11, 2);
        reject(0x80);
        if (rise) {
            rr(0x39, ax, cx, false);
            select32(0xc, cx, ax);
            mov(dx, ax);
            rr(0x29, dx, cx, false);
            reject(0x80);
            rr(0x39, dx, r9, false);
            select32(0xf, r9, dx);
        } else {
            byte(0x3d);
            word(q.width);
            emit({0x0f, 0x9f, 0xc2, 0x0f, 0xb6, 0xd2});
            rr(0x01, r9, dx);
        }
        add(r11, 1);
        rr(0x39, r11, r8);
        resolve(branch(0x82), tail);
        here(done);
    }

    void broadcast(unsigned v, Reg value) {
        wide = false;
        regop(0x6e, 1, v, 0, value);
        wide = true;
        instruction(2, 0x58, false, v, 0, v);
    }
    void signed_sum() {
        rex(true, r9, r9);
        byte(0x63);
        byte(0xc9);
    }
    void gather(int32_t keys) {
        mov(cx, r8);
        load(r8, ports, keys + 8);
        load(r11, ports, keys);
        rr(0x85, r8, r8);
        auto empty = branch(0x84);
        rr(0x85, cx, cx);
        reject(0x84);
        zero(ax);
        if (vex) {
            cmp(r8, 8);
            auto few = branch(0x82);
            lea(dx, cx, -1);
            broadcast(3, dx);
            regop(0xef, 1, 7, 7, 7);
            regop(0xef, 1, 5, 5, 5);
            regop(0x76, 1, 6, 6, 6);
            mov(dx, r8);
            arithmetic(4, dx, -8);
            const auto group = bytes.size();
            Pack::load(0, {r11, ax, 2, 0, {}});
            // Clamp before forming any address. An out-of-range key,
            // including a negative index, invalidates the whole batch.
            instruction(2, 0x3b, false, 2, 0, 3);
            regop(0x76, 1, 1, 2, 0);
            regop(0xdb, 1, 6, 6, 1);
            regop(0x76, 1, 4, 4, 4);
            Memory src{r10, 2, 2, 0, {}};
            prefix(1, 4, &src, 2, false, 0);
            byte(0x92);
            modrm(0, src); // vgatherdps
            magnitude(7, 0);
            regop(0xfe, 1, 5, 5, 0);
            add(ax, 8);
            rr(0x39, ax, dx);
            resolve(branch(0x82), group);
            regop(0x50, 0, dx, 0, 6);
            cmp(dx, 255);
            reject(0x85);
            bound(7, r8);
            horizontal32(r9, 5, 0xfe);
            wide = false;
            here(few);
        }
        rr(0x39, ax, r8);
        auto done = branch(0x83);
        auto tail = bytes.size();
        load32(dx, r11, 0, ax, 2);
        rr(0x39, dx, cx);
        reject(0x83);
        operand(0x03, r9, r10, 0, dx, 2);
        reject(0x80);
        add(ax, 1);
        rr(0x39, ax, r8);
        resolve(branch(0x82), tail);
        here(done);
        signed_sum();
        here(empty);
    }
    void reset_weight(const ir::Aggregate& q) {
        add(cx, 1);
        cmp(cx, int32_t(q.bias + q.width));
        select32(0x4, cx, ax);
    }
    void periodic(const ir::Aggregate& q) {
        zero(r11);
        if (vex && 32 % q.width == 0) {
            cmp(r8, 32);
            auto few = branch(0x82);
            wide = true;
            for (auto v : {4u, 5u, 6u, 7u})
                regop(0xef, 1, v, v, v);
            if (q.base)
                constant(12, [](unsigned) { return 1u; });
            for (unsigned k = 0; k < 4; ++k)
                constant(8 + k, [&](unsigned i) { return q.bias + (k * 8 + i) % q.width; });
            mov(dx, r8);
            arithmetic(4, dx, -32);
            auto start = bytes.size();
            for (unsigned k = 0; k < 4; ++k) {
                Pack::load(0, {r10, r11, 2, 32 * k, {}});
                if (q.base) {
                    regop(0x76, 1, 1, 0, 4);
                    regop(0xeb, 1, 6, 6, 1);
                    regop(0xfa, 1, 0, 0, 12);
                }
                magnitude(7, 0);
                instruction(2, 0x40, false, 0, 0, 8 + k);
                regop(0xfe, 1, 5, 5, 0);
            }
            add(r11, 32);
            rr(0x39, r11, dx);
            resolve(branch(0x82), start);
            if (q.base) {
                instruction(2, 0x17, false, 6, 0, 6);
                reject(0x85);
            }
            bound(7, r8, q.width - 1 + q.bias);
            horizontal32(r9, 5, 0xfe);
            wide = false;
            here(few);
        }
        rr(0x39, r11, r8);
        auto done = branch(0x83);
        imm(ax, q.bias);
        mov(cx, ax);
        auto tail = bytes.size();
        load32(dx, r10, 0, r11, 2);
        if (q.base) {
            rr(0x85, dx, dx, false);
            reject(0x84);
            emit({0x83, 0xea, 0x01});
            reject(0x80);
        }
        emit({0x0f, 0xaf, 0xd1});
        reject(0x80);
        rr(0x01, r9, dx, false);
        reject(0x80);
        reset_weight(q);
        add(r11, 1);
        rr(0x39, r11, r8);
        resolve(branch(0x82), tail);
        here(done);
        signed_sum();
    }
    void transposed(const ir::Aggregate& q, int32_t port) {
        // A transposed cell at (column,row) has linear index
        // column*height+row. A period dividing height removes the
        // column, so the complete original row shares one weight.
        if (!vex) {
            reject(0);
            return;
        }
        rr(0x85, r8, r8);
        reject(0x84);
        load(cx, ports, int32_t(offsetof(loop::Frame, height)) + port / 2);
        rr(0x85, cx, cx);
        reject(0x84);
        mov(ax, r8);
        zero(dx);
        emit({0xf7, 0xf1});
        mov(r11, ax);
        arithmetic(4, ax, 7);
        reject(0x85);
        mov(ax, cx);
        zero(dx);
        imm(cx, q.width);
        emit({0xf7, 0xf1});
        rr(0x85, dx, dx);
        reject(0x85);
        wide = true;
        regop(0xef, 1, 7, 7, 7);
        regop(0xef, 1, 5, 5, 5);
        imm(ax, q.bias);
        mov(cx, ax);
        auto row = bytes.size();
        broadcast(3, cx);
        lea(dx, r9, 0, r11);
        auto k = bytes.size();
        Pack::load(0, {r10, r9, 2, 0, {}});
        magnitude(7, 0);
        instruction(2, 0x40, false, 0, 0, 3);
        regop(0xfe, 1, 5, 5, 0);
        add(r9, 8);
        rr(0x39, r9, dx);
        resolve(branch(0x82), k);
        reset_weight(q);
        rr(0x39, r9, r8);
        resolve(branch(0x82), row);
        bound(7, r8, q.width - 1 + q.bias);
        horizontal32(r9, 5, 0xfe);
        wide = false;
        signed_sum();
    }
};
} // namespace hap::x64::loops

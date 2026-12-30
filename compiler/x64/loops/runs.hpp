#pragma once
#include "x64/loops/aggregates.hpp"
#include "ir/byte_span.hpp"

namespace hap::x64::loops {
class Runs : public Observations {
    void remaining(Reg from, unsigned port, int32_t count) {
        load(dx, ports, int32_t(port * 16 + 8));
        rr(0x29, dx, from);
        reject(0x82);
        cmp(dx, count);
        reject(0x82);
    }
    void verbatim(unsigned width, bool decode) {
        const unsigned in = decode ? 1 : 0, out = decode ? 0 : 1;
        if (!decode) {
            operand(0xc6, ax, r11);
            byte(0);
        }
        unsigned j = 0;
        if (vex) {
            wide = true;
            for (; j + 32 <= width; j += 32) {
                Pack::load(0, {r10, -1, 0, in + j, {}});
                Pack::store(0, {r11, -1, 0, out + j, {}});
            }
            wide = false;
        }
        for (; j + 8 <= width; j += 8) {
            load(dx, r10, int32_t(in + j));
            store(dx, r11, int32_t(out + j));
        }
        for (; j < width; ++j) {
            byte_at(dx, r10, none, int32_t(in + j));
            operand(0x88, dx, r11, int32_t(out + j));
        }
        lea(ax, bp, int32_t(1 + width));
    }
    // A bit denotes a run ending at that byte. The last comparison
    // starts one byte earlier to keep both reads within the block.
    // Replace its redundant comparison with the mandatory final bit.
    void boundaries(const ir::ByteSpan& op) {
        static constexpr Reg masks[] = {bx, si, di, r12, r13, r8, r9};
        auto n = op.width / 32;
        wide = true;
        zero(dx);
        for (unsigned j = 0; j < n; ++j) {
            auto r = masks[j];
            auto off = j * 32 - unsigned(j + 1 == n);
            Pack::load(0, {r10, -1, 0, off, {}});
            memop(0x74, 1, 1, 0, {r10, -1, 0, off + 1, {}});
            regop(0xd7, 1, r, 0, 1);
            if (j + 1 == n)
                shift(r, 5, 1, false);
            rex(false, 2, r);
            byte(0xf7);
            byte(0xd0 + (r & 7));
            byte(0xf3);
            rex(false, ax, r);
            emit({0x0f, 0xb8});
            byte(0xc0 + (r & 7));
            rr(0x01, dx, ax, false);
        }
        wide = false;
        cmp(dx, int32_t(op.limit));
        auto uncompressed = branch(0x83);
        operand(0x88, dx, r11);
        lea(bp, bp, 1, dx, 1);
        zero(cx);
        for (unsigned j = 0; j < n; ++j) {
            auto bits = masks[j];
            rr(0x85, bits, bits, false);
            auto empty = branch(0x84);
            auto run = bytes.size();
            rex(false, ax, bits);
            emit({0x0f, 0xbc});
            byte(0xc0 + (bits & 7));
            add(ax, int32_t(1 + 32 * j));
            mov(dx, ax);
            rr(0x29, dx, cx, false);
            operand(0x88, dx, r11, 1);
            byte_at(dx, r10, cx);
            operand(0x88, dx, r11, 2);
            mov(cx, ax);
            add(r11, 2);
            lea(dx, bits, -1);
            rr(0x21, bits, dx, false);
            resolve(branch(0x85), run);
            here(empty);
        }
        mov(ax, bp);
        auto done = branch(0);
        here(uncompressed);
        verbatim(op.width, false);
        here(done);
    }
    void scalar_runs(const ir::ByteSpan& op) {
        zero(r8);
        zero(r9);
        auto run = bytes.size();
        lea(dx, r9, 1);
        cmp(dx, int32_t(op.limit));
        auto raw = branch(0x83);
        mov(cx, r8);
        byte_at(si, r10, r8);
        auto forward = bytes.size();
        add(r8, 1);
        cmp(r8, int32_t(op.width));
        auto finished = branch(0x83);
        byte_at(dx, r10, r8);
        rr(0x39, dx, si, false);
        resolve(branch(0x84), forward);
        here(finished);
        mov(dx, r8);
        rr(0x29, dx, cx);
        operand(0x88, dx, r11, 1, r9, 1);
        operand(0x88, si, r11, 2, r9, 1);
        add(r9, 1);
        cmp(r8, int32_t(op.width));
        resolve(branch(0x82), run);
        operand(0x88, r9, r11);
        lea(ax, bp, 1, r9, 1);
        auto done = branch(0);
        here(raw);
        verbatim(op.width, false);
        here(done);
    }
    void restore(const ir::ByteSpan& op) {
        byte_at(r8, r10);
        rr(0x85, r8, r8);
        auto raw = branch(0x84);
        lea(si, bp, 1, r8, 1);
        operand(0x3b, si, ports, int32_t(op.src * 16 + 8), none, 0, true);
        reject(0x87);
        zero(r9);
        auto pair = bytes.size();
        byte_at(dx, r10, none, 1);
        rr(0x01, dx, r9);
        cmp(dx, int32_t(op.width));
        reject(0x87);
        rr(0x39, dx, r9);
        reject(0x86);
        // The private recovery buffer has a checked vector of slack.
        // Overlapping writes are overwritten by the subsequent run.
        if (vex) {
            wide = true;
            Memory item{r10, -1, 0, 2, {}};
            prefix(1, 0, &item, 2, false, 0);
            byte(0x78);
            modrm(0, item);
        } else
            byte_at(cx, r10, none, 2);
        auto repeat = bytes.size();
        if (vex) {
            Pack::store(0, {r11, r9, 0, 0, {}});
            add(r9, 32);
        } else {
            operand(0x88, cx, r11, 0, r9);
            add(r9, 1);
        }
        rr(0x39, r9, dx);
        resolve(branch(0x82), repeat);
        if (vex)
            mov(r9, dx);
        add(r10, 2);
        sub(r8, 1);
        resolve(branch(0x85), pair);
        wide = false;
        cmp(r9, int32_t(op.width));
        reject(0x85);
        mov(ax, si);
        auto done = branch(0);
        here(raw);
        remaining(bp, op.src, int32_t(op.width + 1));
        verbatim(op.width, true);
        here(done);
    }

  protected:
    explicit Runs(obj::Image& os) : Observations(os) {}
    bool population = false;
    void codec(const ir::ByteSpan& op) {
        bool decode = op.kind == ir::ByteSpan::Kind::decode_runs;
        remaining(ax, op.src, decode ? 1 : int32_t(op.width));
        remaining(cx, op.dst, decode ? int32_t(op.width + (vex ? 31 : 0)) : int32_t(op.width + 1));
        rr(0x01, r10, ax);
        rr(0x01, r11, cx);
        mov(bp, decode ? ax : cx);
        if (decode)
            restore(op);
        else if (vex && population && op.packed_runs())
            boundaries(op);
        else
            scalar_runs(op);
    }
};
} // namespace hap::x64::loops

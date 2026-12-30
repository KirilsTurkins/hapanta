#pragma once
#include "x64/loops/series.hpp"

namespace hap::x64::loops {
class Distribution : public Series {
  protected:
    explicit Distribution(obj::Image& os) : Series(os) {}
    void size_is(Reg n, int32_t port) {
        operand(0x3b, n, ports, port + 8, none, 0, true);
        reject(0x85);
    }
    void size_fits(Reg n, int32_t port) {
        operand(0x3b, n, ports, port + 8, none, 0, true);
        reject(0x87);
    }
    // Each loop port occupies 16 bytes. The domain field alongside
    // it occupies one dword. An unknown domain compares above every
    // buffer length that can enter a loop.
    static constexpr int32_t upper(int32_t port) {
        return int32_t(offsetof(loop::Frame, upper)) + port / 4;
    }
    size_t unproven(int32_t keys, Reg entries) {
        operand(0x3b, entries, ports, upper(keys));
        return branch(0x86);
    }
    // Both passes over a port use the same checked extent. The tail
    // starts at its first unconsumed element, including on empty input.
    template <class Emit> void groups_of(Reg n, Reg i, Reg stop, unsigned width, Emit body) {
        mov(stop, n);
        arithmetic(4, stop, -int(width));
        auto few = branch(0x84);
        auto top = bytes.size();
        body();
        add(i, int(width));
        rr(0x39, i, stop);
        resolve(branch(0x82), top);
        here(few);
    }
    template <class Emit> void remainder(Reg n, Reg i, Emit body) {
        rr(0x39, i, n);
        auto done = branch(0x83);
        auto tail = bytes.size();
        body();
        add(i, 1);
        rr(0x39, i, n);
        resolve(branch(0x82), tail);
        here(done);
    }
    // Validate all complete groups before issuing independent reads
    // or updates. Unsigned maxima include the high bit of negative keys.
    // The remaining keys are always checked at the point of use.
    void check_keys(Reg keys, Reg n, Reg limit) {
        wide = true;
        zero(ax);
        regop(0xef, 1, 2, 2, 2);
        regop(0xef, 1, 3, 3, 3);
        groups_of(n, ax, cx, 16, [&] {
            for (unsigned v : {2u, 3u}) {
                Memory m{keys, ax, 2, (v - 2) * 32, {}};
                prefix(1, v, &m, 2, false, v);
                byte(0x3f); // vpmaxud
                modrm(v, m);
            }
        });
        instruction(2, 0x3f, false, 2, 2, 3);
        horizontal32(dx, 2, 0x3f);
        rr(0x39, dx, limit);
        reject(0x83);
        wide = false;
        zero(ax);
    }
    // Each accumulator can be split into two independent unsigned
    // words when the full sum is proven to fit a signed word. An event
    // goes to the lane of its ordinal. Even a single hot key need not
    // serialize all updates. Each workspace here is private to the fold.
    size_t split_groups(int32_t keys, int32_t values) {
        auto check = unproven(keys, bp);
        load32(dx, ports, upper(values));
        rex(true, dx, r8);
        emit({0x0f, 0xaf, 0xd0}); // imul rdx,r8
        cmp(dx, INT32_MAX);
        auto large = branch(0x87);
        groups_of(r8, ax, cx, 16, [&] {
            for (int d = 0; d < 64; d += 8) {
                load(dx, r10, d, ax, 2);
                load(r11, si, d, ax, 2);
                rr(0x89, di, dx, false);
                shift(dx, 5, 32);
                operand(0x01, r11, bx, 0, di, 3);
                shift(r11, 5, 32);
                operand(0x01, r11, bx, 4, dx, 3);
            }
        });
        remainder(r8, ax, [&] {
            load32(dx, r10, 0, ax, 2);
            load32(di, si, 0, ax, 2);
            operand(0x01, di, bx, 0, dx, 3);
        });
        zero(ax);
        wide = true;
        regop(0xef, 1, 2, 2, 2);
        groups_of(bp, ax, cx, 8, [&] {
            for (unsigned d : {0u, 32u}) {
                Pack::load(0, {bx, ax, 3, d, {}});
                regop(0x73, 1, 2, 1, 0);
                byte(32);
                regop(0xfe, 1, 0, 0, 1);
                // The high half is bounded by the combined sum.
                instruction(2, 0x3f, false, 2, 2, 0);
            }
        });
        horizontal32(r9, 2, 0x3f);
        wide = false;
        remainder(bp, ax, [&] {
            load32(dx, bx, 0, ax, 3);
            operand(0x03, dx, bx, 4, ax, 3);
            rr(0x39, dx, r9);
            select32(7, r9, dx);
        });
        auto done = branch(0);
        here(check);
        here(large);
        return done;
    }
    void grouped_max(int32_t keys, int32_t values, int32_t workspace) {
        size_is(r8, values);
        load(si, ports, values);
        load(bx, ports, workspace);
        load(bp, ports, workspace + 8);
        rr(0x85, bp, bp);
        reject(0x84);
        zero(ax);
        const auto split = vex ? split_groups(keys, values) : 0;
        // Accumulate zero-extended words. Even if every item lands
        // in one bucket its total is below 2^63, since n <= INT32_MAX.
        // A final check proves each addend and each prefix in that
        // bucket is in [0,INT32_MAX], including for skewed groups.
        if (vex) {
            operand(0x3b, bp, ports, upper(keys));
            auto assigned = branch(0x87);
            check_keys(r10, r8, bp);
            here(assigned);
            groups_of(r8, ax, cx, 16, [&] {
                for (int d = 0; d < 64; d += 8) {
                    load32(dx, r10, d, ax, 2);
                    load32(di, r10, d + 4, ax, 2);
                    load32(r11, si, d, ax, 2);
                    load32(r12, si, d + 4, ax, 2);
                    operand(0x01, r11, bx, 0, dx, 3, true);
                    operand(0x01, r12, bx, 0, di, 3, true);
                }
            });
        }
        remainder(r8, ax, [&] {
            load32(dx, r10, 0, ax, 2);
            rr(0x39, dx, bp);
            reject(0x83);
            load32(di, si, 0, ax, 2);
            operand(0x01, di, bx, 0, dx, 3, true);
        });
        zero(ax);
        if (vex) {
            wide = true;
            regop(0xef, 1, 2, 2, 2);
            regop(0xef, 1, 3, 3, 3);
            groups_of(bp, ax, cx, 8, [&] {
                for (unsigned d : {0u, 32u}) {
                    Pack::load(0, {bx, ax, 3, d, {}});
                    regop(0xeb, 1, 3, 3, 0);
                    instruction(2, 0x3f, false, 2, 2, 0);
                }
            });
            // The unsigned maximum of both halves is the desired
            // maximum only when bits 31..63 of every sum are zero.
            regop(0x73, 1, 2, 3, 3);
            byte(31);
            instruction(2, 0x17, false, 3, 0, 3);
            reject(0x85);
            horizontal32(r9, 2, 0x3f);
            wide = false;
        }
        remainder(bp, ax, [&] {
            load(dx, bx, 0, ax, 3);
            cmp(dx, INT32_MAX);
            reject(0x87);
            rr(0x39, dx, r9);
            select32(7, r9, dx);
        });
        if (split)
            here(split);
    }
    void dense_prefix() {
        zero(ax);
        zero(dx);
        if (vex) {
            wide = true;
            regop(0xef, 1, 4, 4, 4);
            groups_of(bp, ax, cx, 8, [&] {
                Pack::load(0, {bx, ax, 2, 0, {}});
                prefix_eight();
                Pack::store(0, {bx, ax, 2, 0, {}});
            });
            extract(dx, 4);
            wide = false;
        }
        remainder(bp, ax, [&] {
            operand(0x03, dx, bx, 0, ax, 2);
            store32(dx, bx, 0, ax, 2);
        });
    }
    void key_ranges(const ir::Aggregate& op, int32_t values, int32_t queries, int32_t workspace) {
        size_is(r8, values);
        load(si, ports, values);
        load(bx, ports, workspace);
        load(bp, ports, workspace + 8);
        zero(ax);
        zero(cx);
        zero(r12);
        remainder(r8, ax, [&] {
            load32(dx, r10, 0, ax, 2);
            rr(0x39, dx, cx);
            reject(0x82);
            mov(cx, dx);
            add(dx, 1);
            rr(0x39, dx, bp);
            reject(0x83);
            load32(r11, si, 0, ax, 2);
            // Zero-extended inputs and a checked total establish a
            // nonnegative bound for every subtree of the new scan.
            rr(0x01, r12, r11);
            cmp(r12, INT32_MAX);
            reject(0x87);
            operand(0x01, r11, bx, 0, dx, 2);
        });
        dense_prefix();
        load(r8, ports, queries + 8);
        load(r10, ports, queries);
        sub(bp, int32_t(op.width));
        reject(0x82);
        zero(ax);
        remainder(r8, ax, [&] {
            load32(dx, r10, 0, ax, 2);
            rr(0x39, dx, bp);
            reject(0x83);
            load32(cx, bx, int32_t(op.width * 4), dx, 2);
            operand(0x2b, cx, bx, 0, dx, 2);
            rr(0x01, r9, cx, false);
            reject(0x80);
        });
    }
    void count_keys(Reg src, bool sorted) {
        zero(ax);
        zero(r12);
        // Long sorted runs contribute once per boundary. Compare
        // adjacent packs at their true positions, including lane zero.
        if (vex && sorted) {
            cmp(r8, 128);
            auto few = branch(0x82);
            wide = true;
            load32(r12, src);
            rr(0x39, r12, bp);
            reject(0x83);
            zero(di);
            lea(cx, r8, -1);
            arithmetic(4, cx, -8);
            auto batch = bytes.size();
            Pack::load(0, {src, ax, 2, 0, {}});
            memop(0x76, 1, 1, 0, {src, ax, 2, 4, {}});
            regop(0x50, 0, dx, 0, 1);
            arithmetic(6, dx, 255);
            auto uniform = branch(0x84);
            auto changed = bytes.size();
            rex(false, si, dx);
            emit({0x0f, 0xbc});
            byte(0xc0 + ((si & 7) << 3) + (dx & 7));
            lea(si, ax, 1, si);
            // Close the current run at the first differing item.
            mov(r11, si);
            rr(0x29, r11, di);
            operand(0x01, r11, bx, 0, r12, 2);
            mov(di, si);
            load32(r11, src, 0, si, 2);
            rr(0x39, r11, r12);
            reject(0x82);
            rr(0x39, r11, bp);
            reject(0x83);
            mov(r12, r11);
            lea(si, dx, -1);
            rr(0x21, dx, si);
            resolve(branch(0x85), changed);
            here(uniform);
            add(ax, 8);
            rr(0x39, ax, cx);
            resolve(branch(0x82), batch);
            add(ax, 1);
            mov(si, ax);
            rr(0x29, si, di);
            operand(0x01, si, bx, 0, r12, 2);
            here(few);
            wide = false;
        }
        remainder(r8, ax, [&] {
            load32(dx, src, 0, ax, 2);
            rr(0x39, dx, bp);
            reject(0x83);
            if (sorted) {
                rr(0x39, dx, r12);
                reject(0x82);
                mov(r12, dx);
            }
            operand(0xff, ax, bx, 0, dx, 2);
        });
    }
    void rank_keys(const ir::Aggregate& op, int32_t other, int32_t result, int32_t workspace) {
        if (op.base)
            size_is(r8, other);
        load(bx, ports, workspace);
        load(bp, ports, workspace + 8);
        load(r13, ports, result);
        mov(cx, r8);
        if (op.base)
            rr(0x01, cx, cx);
        add(cx, 7);
        size_fits(cx, result);
        count_keys(r10, op.base != 0);
        if (op.base) {
            load(r10, ports, other);
            count_keys(r10, true);
        }
        // Each live run writes complete packs. Any overhang is
        // overwritten by the next run or lies in the private padding.
        zero(ax);
        zero(si);
        remainder(bp, ax, [&] {
            load32(dx, bx, 0, ax, 2);
            rr(0x85, dx, dx);
            auto empty = branch(0x84);
            rr(0x01, dx, si);
            if (vex) {
                broadcast(0, ax);
                auto fill = bytes.size();
                Pack::store(0, {r13, si, 2, 0, {}});
                add(si, 8);
                rr(0x39, si, dx);
                resolve(branch(0x82), fill);
                mov(si, dx);
                wide = false;
            } else {
                auto fill = bytes.size();
                store32(ax, r13, 0, si, 2);
                add(si, 1);
                rr(0x39, si, dx);
                resolve(branch(0x82), fill);
            }
            here(empty);
        });
        mov(r8, si);
        mov(r10, r13);
        auto untagged = op;
        untagged.base = 0;
        periodic(untagged);
    }
};
} // namespace hap::x64::loops

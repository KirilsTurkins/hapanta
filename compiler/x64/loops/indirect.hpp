#pragma once
#include "x64/loops/widths.hpp"

namespace hap::x64::loops {
class Indirect : public Probes {
    // N writes into N cells form a permutation exactly when every
    // cell was written. Preserve the actual output with a zero hole
    // marker. An unencodable value, duplicate or invalid index replays.
    void place(int32_t keys, int32_t output, unsigned scale) {
        size_is(r8, keys);
        size_is(r8, output);
        load(si, ports, keys);
        load(bx, ports, output);
        zero(ax);
        auto write = [&](int d, bool bounded) {
            load32(dx, si, d, ax, 2);
            load32(di, r10, d, ax, 2);
            if (!bounded) {
                rr(0x39, dx, r8);
                reject(0x83);
            }
            if (!scale) {
                cmp(di, 255);
                reject(0x83);
                add(di, 1);
                rex(false, di, bx, dx, true);
                byte(0x88);
                address(di, bx, 0, dx);
            } else {
                // Bias modulo 2^32. Only -1 collides with the marker.
                // The word path has already proven 0 <= v < 65535.
                add(di, 1);
                if (scale == 1)
                    byte(0x66);
                store32(di, bx, 0, dx, scale);
            }
        };
        const auto bounds = scale == 1 ? 0 : unproven(keys, r8);
        groups_of(r8, ax, cx, 8, [&] {
            for (int j = 0; j < 8; ++j)
                write(4 * j, true);
        });
        if (bounds) {
            auto done = branch(0);
            here(bounds);
            groups_of(r8, ax, cx, 4, [&] {
                for (int j = 0; j < 4; ++j)
                    write(4 * j, false);
            });
            here(done);
        }
        remainder(r8, ax, [&] { write(0, scale == 1); });
        mov(r10, bx);
    }
    void byte_weights(const ir::Aggregate& op) {
        auto max = std::max(op.width - 1 + op.bias, 1u);
        // Positive byte weights through 64 give a two-term sum below
        // 32768. Bound each dword accumulation, then add in 64 bits.
        auto limit = uint64_t(INT32_MAX) * 8 / (255 * max);
        cmp(r8, int32_t(limit));
        reject(0x87);
        wide = true;
        regop(0xef, 1, 3, 3, 3);
        regop(0xef, 1, 4, 4, 4);
        regop(0xef, 1, 5, 5, 5);
        regop(0x76, 1, 6, 6, 6);
        constant(7, [](unsigned) { return 0x00010001u; });
        constant(8, [&](unsigned i) {
            uint32_t v = 0;
            for (unsigned k = 0; k < 4; ++k)
                v |= (op.bias + (i * 4 + k) % op.width) << (8 * k);
            return v;
        });
        groups_of(r8, r11, cx, 32, [&] {
            Pack::load(0, {r10, r11, 0, 0, {}});
            regop(0x74, 1, 1, 0, 3);
            regop(0xeb, 1, 4, 4, 1);
            regop(0xfc, 1, 0, 0, 6);
            instruction(2, 0x04, false, 0, 0, 8);
            regop(0xf5, 1, 0, 0, 7);
            regop(0xfe, 1, 5, 5, 0);
        });
        instruction(2, 0x17, false, 4, 0, 4);
        reject(0x85);
        instruction(3, 0x19, false, 5, 0, 2);
        byte(1);
        instruction(2, 0x35, false, 2, 0, 2);
        instruction(2, 0x35, false, 5, 0, 5);
        regop(0xd4, 1, 5, 5, 2);
        sum64(5, r9);
        cmp(r9, INT32_MAX);
        reject(0x87);
        wide = false;
    }
    void coverage(bool narrow = false) {
        zero(ax);
        if (vex) {
            wide = true;
            regop(0xef, 1, 3, 3, 3);
            regop(0xef, 1, 5, 5, 5);
            groups_of(r8, ax, cx, narrow ? 32u : 16u, [&] {
                for (unsigned d : {0u, 32u}) {
                    memop(narrow ? 0x75 : 0x76, 1, 1, 3, {r10, ax, narrow ? 1u : 2u, d, {}});
                    regop(0xeb, 1, 5, 5, 1);
                }
            });
            instruction(2, 0x17, false, 5, 0, 5);
            reject(0x85);
            wide = false;
        }
        remainder(r8, ax, [&] {
            if (narrow)
                load_word(dx, r10, ax);
            else
                load32(dx, r10, 0, ax, 2);
            rr(0x85, dx, dx, false);
            reject(0x84);
        });
    }
    // A dense index is private to this operation. If full words
    // would exceed L1 but half words fit, materialize the complete
    // permutation in the narrower form. All guards precede the writes.
    size_t resident_index(int32_t values, int32_t positions, int32_t probes, int32_t output) {
        std::vector<size_t> ordinary;
        cmp(r8, int32_t(data_cache / 4));
        ordinary.push_back(branch(0x86));
        cmp(r8, int32_t(data_cache / 2));
        ordinary.push_back(branch(0x87));
        ordinary.push_back(unproven(positions, r8));
        load32(dx, ports, upper(values));
        cmp(dx, 65535);
        ordinary.push_back(branch(0x83));
        accumulated(values, probes, ordinary);
        rr(0x39, bp, r8);
        ordinary.push_back(branch(0x82));
        place(positions, output, 1);
        coverage(true);
        load(si, ports, probes);
        zero(ax);
        independent(true);
        remainder(bp, ax, [&] {
            load32(dx, si, 0, ax, 2);
            add_entry(r9, dx, true);
        });
        rr(0x29, r9, bp, false);
        auto complete = branch(0);
        for (auto v : ordinary)
            here(v);
        return complete;
    }
    void read_table(int32_t keys, bool encoded) {
        load(bp, ports, keys + 8);
        load(si, ports, keys);
        zero(ax);
        zero(di);
        // Probe first. Sum the selected unsigned words in 64 bits.
        // Zero markers have already been excluded, so subtracting
        // the bias once per probe also gives a nonnegative sum.
        if (vex) {
            check_keys(si, bp, r8);
            groups_of(bp, ax, cx, 16, [&] {
                for (int d = 0; d < 64; d += 8) {
                    load32(dx, si, d, ax, 2);
                    load32(r11, si, d + 4, ax, 2);
                    load32(dx, r10, 0, dx, 2);
                    load32(r11, r10, 0, r11, 2);
                    rr(0x01, r9, dx);
                    rr(0x01, di, r11);
                }
            });
            rr(0x01, r9, di);
        }
        remainder(bp, ax, [&] {
            load32(dx, si, 0, ax, 2);
            rr(0x39, dx, r8);
            reject(0x83);
            load32(dx, r10, 0, dx, 2);
            rr(0x01, r9, dx);
        });
        if (encoded)
            rr(0x29, r9, bp);
        cmp(r9, INT32_MAX);
        auto safe = branch(0x86);
        // Signed values or a large total. All indices are known to be
        // legal. Evaluate the original prefixes and check each addition.
        zero(ax);
        zero(r9);
        remainder(bp, ax, [&] {
            load32(dx, si, 0, ax, 2);
            load32(dx, r10, 0, dx, 2);
            if (encoded)
                sub(dx, 1);
            rr(0x01, r9, dx, false);
            reject(0x80);
        });
        signed_sum();
        here(safe);
    }

  protected:
    explicit Indirect(obj::Image& os) : Probes(os) {}
    void permuted(const ir::Aggregate& op, int32_t keys, int32_t output) {
        place(keys, output, 0);
        zero(r11);
        if (vex && 32 % op.width == 0 && op.width + op.bias <= 65)
            byte_weights(op);
        imm(ax, op.bias);
        mov(cx, ax);
        remainder(r8, r11, [&] {
            byte_at(dx, r10, r11);
            rr(0x85, dx, dx);
            reject(0x84);
            sub(dx, 1);
            emit({0x0f, 0xaf, 0xd1});
            rr(0x01, r9, dx, false);
            reject(0x80);
            reset_weight(op);
        });
    }
    void reindexed(int32_t values, int32_t positions, int32_t probes, int32_t output) {
        const auto small = data_cache ? resident_index(values, positions, probes, output) : 0;
        place(positions, output, 2);
        coverage();
        auto done = classified(values, probes, true);
        read_table(probes, true);
        here(done);
        if (small)
            here(small);
    }
    void indexed(int32_t values, int32_t keys) {
        auto bounded = classified(values, keys, false);
        if (!vex || !outer_cache)
            gather(keys);
        else {
            cmp(r8, int32_t(outer_cache / 4));
            auto large = branch(0x87);
            read_table(keys, false);
            auto done = branch(0);
            here(large);
            gather(keys);
            here(done);
        }
        here(bounded);
    }
};
} // namespace hap::x64::loops

#pragma once
#include "x64/loops/distribution.hpp"

namespace hap::x64::loops {
class Probes : public Distribution {
  protected:
    void load_word(Reg dst, Reg base, Reg index) {
        rex(false, dst, base, index);
        emit({0x0f, 0xb7});
        address(dst, base, 0, index, 1);
    }
    void add_entry(Reg sum, Reg key, bool narrow) {
        if (narrow) {
            load_word(key, r10, key);
            rr(0x01, sum, key, false);
        } else
            operand(0x03, sum, r10, 0, key, 2);
    }
    // All probes use the original table's value bound. A permutation
    // preserves it. Even in the case of all equal probes every source
    // prefix fits, because no term is negative and n * upper fits.
    void accumulated(int32_t values, int32_t keys, std::vector<size_t>& ordinary) {
        load(bp, ports, keys + 8);
        load(si, ports, keys);
        ordinary.push_back(unproven(keys, r8));
        load32(dx, ports, upper(values));
        rex(true, dx, bp);
        emit({0x0f, 0xaf, 0xd5}); // imul rdx,rbp
        cmp(dx, INT32_MAX);
        ordinary.push_back(branch(0x87));
    }
    void independent(bool narrow = false) {
        // Only a private index may use a smaller value type. Every
        // direct lookup reads the original four-byte element.
        zero(r11);
        zero(r12);
        zero(r13);
        constexpr Reg sums[] = {r9, r11, r12, r13};
        groups_of(bp, ax, cx, 16, [&] {
            for (unsigned j = 0; j < 16; j += 2) {
                // Both indices are proven. Share a load, then let
                // the two table reads issue independently.
                load(dx, si, 4 * int(j), ax, 2);
                rr(0x89, di, dx, false);
                shift(dx, 5, 32);
                add_entry(sums[j % 4], di, narrow);
                add_entry(sums[(j + 1) % 4], dx, narrow);
            }
        });
        rr(0x01, r9, r11, false);
        rr(0x01, r12, r13, false);
        rr(0x01, r9, r12, false);
    }
    void parallel() {
        wide = true;
        for (unsigned j = 0; j < 4; ++j)
            regop(0xef, 1, 8 + j, 8 + j, 8 + j);
        groups_of(bp, ax, cx, 32, [&] {
            for (unsigned j = 0; j < 4; ++j) {
                Pack::load(j, {si, ax, 2, j * 32, {}});
                regop(0x76, 1, 4 + j, 4 + j, 4 + j);
                Memory src{r10, int(j), 2, 0, {}};
                prefix(1, 4 + j, &src, 2, false, 12);
                byte(0x92);
                modrm(12, src);
                regop(0xfe, 1, 8 + j, 8 + j, 12);
            }
        });
        regop(0xfe, 1, 8, 8, 9);
        regop(0xfe, 1, 10, 10, 11);
        regop(0xfe, 1, 8, 8, 10);
        horizontal32(r9, 8, 0xfe);
        wide = false;
    }

    explicit Probes(obj::Image& os) : Distribution(os) {}
    size_t classified(int32_t values, int32_t keys, bool encoded) {
        std::vector<size_t> ordinary;
        accumulated(values, keys, ordinary);
        zero(ax);
        if (vex && outer_cache) {
            cmp(r8, int32_t(outer_cache / 4));
            auto resident = branch(0x86);
            parallel();
            auto tail = branch(0);
            here(resident);
            independent();
            here(tail);
        } else
            independent();
        remainder(bp, ax, [&] {
            load32(dx, si, 0, ax, 2);
            operand(0x03, r9, r10, 0, dx, 2);
        });
        // The shifted total is bounded by the unshifted sum plus
        // the probe count. Two signed maxima fit in one unsigned word.
        if (encoded)
            rr(0x29, r9, bp, false);
        auto complete = branch(0);
        for (auto v : ordinary)
            here(v);
        return complete;
    }
};
} // namespace hap::x64::loops

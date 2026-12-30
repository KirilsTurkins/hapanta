#pragma once

#include "x64/pack.hpp"

#include <bit>

namespace hap::x64 {
// Adjacent-pair addition with an unpaired last term carried unchanged.
// Each set bit of the consumed length owns one completed power-of-two
// subtree. This needs at most 64 scalars, independent of the array size.
class Tree : public Pack {
    Memory slot(unsigned offset) const {
        return {4, 10, 3, offset, {}};
    }
    void merge(unsigned offset) {
        load(4, slot(offset));
        if (vex)
            regop(0x58, pp(), 5, 4, 5);
        else {
            regop(0x58, pp(), 4, 4, 5);
            copy(5, 4);
        }
    }
    void carry(unsigned offset, unsigned count) {
        const auto level = static_cast<unsigned>(std::countr_zero(count));
        emit({0x41, 0xba});
        word(level);              // r10 = level
        emit({0x49, 0x89, 0xc3}); // r11 = elements already consumed
        if (level) {
            emit({0x49, 0xc1, 0xeb});
            byte(level);
        }
        const auto head = bytes.size();
        emit({0x49, 0xd1, 0xeb}); // CF = is this level occupied?
        const auto free = branch(0x83);
        merge(offset);
        emit({0x49, 0xff, 0xc2});
        resolve(branch(0), head);
        here(free);
        store(5, slot(offset));
    }
    void horizontal(unsigned dst, unsigned x, unsigned y) {
        regop(0x7c, fp64 ? 1 : 3, dst, x, y);
    }
    void join_halves(unsigned src) {
        prefix(1, 0, nullptr, 3);
        byte(0x19);
        byte(0xc0 | (src << 3) | 4);
        byte(1); // high 128 bits
        wide = false;
        regop(0x58, pp(), 5, src, 4);
    }
    void adjacent_sse(unsigned order) {
        copy(4, 5);
        regop(0xc6, pp(), 4, 4, 4);
        byte(order);
        regop(0x58, pp(), 5, 5, 4);
    }
    // Form one 64-float or 16-double subtree. Shuffle even and odd
    // positions within each 128-bit block, never summing across a
    // subtree boundary. Only the producer uses registers 0..3, so
    // registers 4 and 5 can retain partial sums across compute().
    template <class Compute> void wide_group(Compute compute) {
        wide = evex = true;
        scalar = false;
        auto pair = [&](unsigned dst, unsigned left, unsigned right) {
            const unsigned even = right == 0 ? 1 : 0;
            regop(0xc6, pp(), even, left, right);
            byte(fp64 ? 0x00 : 0x88);
            regop(0xc6, pp(), dst, left, right);
            byte(fp64 ? 0xff : 0xdd);
            regop(0x58, pp(), dst, even, dst);
        };
        copy(4, compute(0));
        pair(5, 4, compute(64));
        if (!fp64) {
            copy(4, compute(128));
            pair(4, 4, compute(192));
            pair(5, 5, 4);
        }
        // Each 128-bit block now holds one subtotal from each input
        // vector. Combine blocks (0,1) and (2,3) in that order.
        prefix(1, 5, nullptr, 3, fp64);
        emit({0x23, 0xe5, 0xb1}); // vshuff32x4 or vshuff64x2
        regop(0x58, pp(), 5, 5, 4);
        prefix(1, 0, nullptr, 3, true);
        emit({0x1b, 0xec, 0x01}); // vextractf64x4 ymm4,zmm5,1
        wide = evex = false;
        regop(0x58, pp(), 5, 5, 4);
        horizontal(5, 5, 5);
        if (!fp64)
            horizontal(5, 5, 5);
        scalar = true;
    }
    // Build a square of lanes x lanes terms. Each occupied level keeps
    // a vector of adjacent subtrees in ZMM16..19. For each new pack,
    // collapse equal levels first inside each 128-bit block and then
    // across pairs of blocks. Every lane now covers one original pack.
    template <class Compute> void register_group(Compute compute) {
        wide = evex = true;
        scalar = false;
        const unsigned packs = fp64 ? 8 : 16;
        for (unsigned j = 0; j < packs; ++j) {
            unsigned value = compute(j * 64), level = 0;
            for (auto bits = j; bits & 1; bits >>= 1, ++level) {
                const auto left = 16 + level;
                const auto shuffle = [&](unsigned dst, bool odd) {
                    const unsigned order = odd ? 0xdd : 0x88;
                    if (level < (fp64 ? 1u : 2u)) {
                        regop(0xc6, pp(), dst, left, value);
                        byte(fp64 ? (odd ? 0xff : 0x00) : order);
                    } else {
                        prefix(1, left, nullptr, 3, fp64, dst, value);
                        byte(0x23);
                        byte(0xc0 | (dst << 3) | value);
                        byte(order);
                    }
                };
                shuffle(4, false);
                shuffle(5, true);
                regop(0x58, pp(), 5, 4, 5);
                value = 5;
            }
            if (j + 1 < packs)
                copy(16 + level, value);
        }
        // Finish the last vector, keeping the left child in lane zero.
        regop(0xc6, pp(), 4, 5, 5);
        byte(fp64 ? 0x55 : 0xb1);
        regop(0x58, pp(), 5, 5, 4);
        if (!fp64) {
            regop(0xc6, pp(), 4, 5, 5);
            byte(0x4e);
            regop(0x58, pp(), 5, 5, 4);
        }
        prefix(1, 5, nullptr, 3, fp64);
        emit({0x23, 0xe5, 0xb1});
        regop(0x58, pp(), 5, 5, 4);
        prefix(1, 0, nullptr, 3, true);
        emit({0x1b, 0xec, 0x01});
        wide = evex = false;
        scalar = true;
        regop(0x58, pp(), 5, 5, 4);
    }
    template <class Compute> void group(unsigned count, Compute compute) {
        if (count == (fp64 ? 64u : 256u)) {
            register_group(compute);
            return;
        }
        if (count == (fp64 ? 16u : 64u)) {
            wide_group(compute);
            return;
        }
        if (count == 1) {
            scalar = true;
            copy(5, compute(0));
            return;
        }
        wide = vex;
        scalar = false;
        const auto first = compute(0);
        if (!vex) {
            copy(5, first);
            if (!fp64)
                adjacent_sse(0xb1);
            adjacent_sse(fp64 ? 1 : 0x4e);
        } else if (count * size() == 32) {
            horizontal(5, first, first);
            if (!fp64)
                horizontal(5, 5, 5);
            join_halves(5);
        } else {
            // The common case has no spills. Reserve 4 and 5 for partial
            // sums while 0..3 compute new products. VHADD never combines
            // terms from opposite halves of a YMM register.
            copy(4, first);
            horizontal(5, 4, compute(32));
            if (!fp64) {
                copy(4, compute(64));
                horizontal(4, 4, compute(96));
                horizontal(5, 5, 4);
            }
            join_halves(5);
            horizontal(5, 5, 5);
            if (!fp64)
                horizontal(5, 5, 5);
        }
        scalar = true;
    }
    template <class Compute> void stream(unsigned offset, unsigned count, Compute compute) {
        compare(count);
        auto skip = branch(0x82);
        auto head = bytes.size();
        group(count, compute);
        carry(offset, count);
        add_index(count);
        decrement(count);
        compare(count);
        resolve(branch(0x83), head);
        here(skip);
    }

  protected:
    explicit Tree(obj::Image& os) : Pack(os) {}
    template <class Compute>
    void tree_sum(unsigned offset, unsigned lanes, unsigned blocks, bool large, unsigned threshold,
                  Compute compute) {
        if (large) {
            size_t short_groups = 0;
            if (threshold) {
                compare(threshold);
                short_groups = branch(0x83);
            }
            stream(offset, lanes * lanes, compute);
            if (short_groups)
                here(short_groups);
        }
        if (lanes * size() == 64) {
            stream(offset, lanes * blocks, compute);
            lanes /= 2;
        }
        if (blocks > 1)
            stream(offset, lanes * blocks, compute);
        if (lanes > 1)
            stream(offset, lanes, compute);
        stream(offset, 1, compute);
        // Combine the right fringe from its smallest complete subtree
        // upward, preserving left + right and singleton negative zero.
        regop(0x57, 0, 5, 5, 5);
        emit({0x48, 0x85, 0xc0});
        auto empty = branch(0x84);
        emit({0x4c, 0x0f, 0xbc, 0xd0}); // bsf r10,rax
        load(5, slot(offset));
        auto first = branch(0);
        auto head = bytes.size();
        emit({0x4c, 0x0f, 0xbc, 0xd0});
        merge(offset);
        here(first);
        emit({0x4c, 0x0f, 0xb3, 0xd0, 0x48, 0x85, 0xc0}); // clear that bit
        resolve(branch(0x85), head);
        here(empty);
        store(5, Memory{8, -1, 0, 0, {}});
    }
};
} // namespace hap::x64

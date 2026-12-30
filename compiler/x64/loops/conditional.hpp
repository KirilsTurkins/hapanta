#pragma once
#include "x64/loops/powers.hpp"

#include <optional>

namespace hap::x64::loops {
class Conditional : public Powers {
    void increment(Reg count) {
        rex(true, 0, count);
        byte(0xff);
        byte(0xc0u + (count & 7));
    }
    size_t irregular(uint32_t mask) {
        rex(false, 0, ports);
        byte(0xf7); // test dword [ports+ascending], mask
        IntegerCode::address(0, ports, int32_t(offsetof(loop::Frame, ascending)));
        word(mask);
        return branch(0x84);
    }
    // With x(i) = x0+i and y(i) = y0+i, the first accepted position
    // is f = max(0, state + strict - x0). Every subsequent acceptance
    // is exactly d = max(1, y0 + strict - x0) rows after its predecessor.
    // Dividing n-1-f by d gives both the number of further updates and
    // the distance from the last update to the end of the range.
    void closed_updates(Reg n, Reg x, Reg y, Reg state, Reg count, int strict, std::vector<size_t>& exits) {
        operand(0x63, cx, x, 0, none, 0, true);
        lea(ax, state, strict);
        rr(0x29, ax, cx);
        rr(0x39, ax, n);
        exits.push_back(branch(0x8d)); // no accepted row
        rr(0x85, ax, ax);
        auto nonnegative = branch(0x89);
        zero(ax);
        here(nonnegative);

        lea(dx, n, -1);
        rr(0x29, dx, ax);
        operand(0x63, state, y, 0, none, 0, true);
        lea(ax, state, strict);
        rr(0x29, ax, cx);
        cmp(ax, 1);
        auto consecutive = branch(0x8e);
        mov(cx, ax);
        mov(ax, dx);
        zero(dx);
        rex(true, 0, cx);
        emit({0xf7, 0xf1}); // div rcx
        rr(0x29, state, dx);
        rr(0x01, count, ax);
        auto combine = branch(0);
        here(consecutive);
        rr(0x01, count, dx);
        here(combine);
        increment(count);
        rr(0x01, state, n);
        sub(state, 1);
        exits.push_back(branch(0));
    }
    // x[i] = x0+i, but y can be arbitrary. On a failed test the state
    // stays fixed until i = state + strict - x0. This index is strictly
    // beyond the failed lane, even when a replacement moved backwards.
    // Use signed 64-bit differences (the jump may be 2^32) and check the
    // whole next group before either column is addressed again.
    template <class Accept> size_t seek_updates(Reg n, Reg x, Reg state, uint8_t skip, Accept accept) {
        constexpr int width = 4;
        operand(0x63, cx, x, 0, none, 0, true);
        if (skip == 0x8e)
            sub(cx, 1);
        lea(dx, n, 1 - width);
        auto first = branch(0);
        const auto seek = bytes.size();
        mov(ax, state);
        rr(0x29, ax, cx);
        const auto check = bytes.size();
        rr(0x39, ax, dx);
        auto few = branch(0x83);
        here(first); // entered with at least sixteen rows
        for (int j = 0; j < width; ++j) {
            operand(0x39, state, x, 4 * j, ax, 2);
            resolve(branch(skip), seek);
            accept(j);
        }
        add(ax, width);
        resolve(branch(0), check);
        return few;
    }
    // Keep comparisons contiguous. Split the less frequent updates
    // around them so the layout solver can choose short jumps on both
    // sides. Each acceptance rejoins the next comparison in source order.
    template <bool progress, class Accept>
    size_t intermittent(Reg n, Reg x, Reg state, uint8_t skip, Accept accept, std::vector<size_t> arrivals) {
        constexpr unsigned split = 8;
        std::array<size_t, 16> change{}, continuation{};
        for (unsigned j = 0; j < split; ++j) {
            change[j] = bytes.size();
            accept(int(j));
            continuation[j] = branch(0);
        }
        for (auto arrival : arrivals)
            here(arrival);
        // All incoming paths have at least sixteen rows left. The
        // sampled path already consumed sixteen out of at least 256.
        mov(cx, n);
        arithmetic(4, cx, -int(change.size()));
        if constexpr (progress) {
            // The input port must survive the loop. Advance a private
            // pointer instead and keep the replacement base in RDX.
            lea(cx, x, 0, cx, 2);
            mov(ax, x);
        }
        const auto top = bytes.size();
        for (unsigned j = 0; j < change.size(); ++j) {
            if constexpr (progress)
                operand(0x39, state, ax, int(j) * 4);
            else
                operand(0x39, state, x, int(j) * 4, ax, 2);
            auto update = branch(skip ^ 1);
            if (j < split) {
                resolve(update, change[j]);
                here(continuation[j]);
            } else {
                change[j] = update;
                continuation[j] = bytes.size();
            }
        }
        if constexpr (progress) {
            add(dx, int(change.size()));
            add(ax, int(change.size()) * 4);
        } else
            add(ax, int(change.size()));
        rr(0x39, ax, cx);
        resolve(branch(0x82), top);
        if constexpr (progress) {
            mov(ax, n);
            arithmetic(4, ax, -int(change.size()));
        }
        auto tail = branch(0);
        for (unsigned j = split; j < change.size(); ++j) {
            here(change[j]);
            accept(int(j));
            resolve(branch(0), continuation[j]);
        }
        return tail;
    }

  protected:
    explicit Conditional(obj::Image& os) : Powers(os) {}
    bool updates(Reg n, Reg x, Reg y, Reg state, Reg count, uint8_t skip, std::optional<int32_t> fixed,
                 uint32_t tests, uint32_t replacements) {
        auto accept = [&](int j) {
            operand(0x63, state, y, j * 4, ax, 2, true);
            increment(count);
        };
        auto step = [&](int j) {
            operand(0x39, state, x, j * 4, ax, 2);
            auto omit = branch(skip);
            accept(j);
            here(omit);
        };
        // Short traversals cannot amortize a separate density test.
        // Longer traversals classify the first sixteen real decisions.
        zero(ax);
        cmp(n, 16);
        auto small = branch(0x82);
        std::vector<size_t> exits;
        std::vector<size_t> remainders;
        const bool seek = tests && replacements && (skip == 0x8c || skip == 0x8e);
        if (replacements) {
            auto ordinary = irregular(replacements);
            if (seek) {
                auto individual = irregular(tests);
                closed_updates(n, x, y, state, count, skip == 0x8e, exits);
                here(individual);
            }
            // Only the replacement column is a unit progression. Keep
            // every comparison but form each accepted value directly.
            operand(0x63, dx, y, 0, none, 0, true);
            auto direct = branch(0);
            remainders.push_back(intermittent<true>(n, x, state, skip,
                                                    [&](int j) {
                                                        lea(state, dx, j);
                                                        increment(count);
                                                    },
                                                    {direct}));
            here(ordinary);
            if (seek) {
                auto irregular_tests = irregular(tests);
                remainders.push_back(seek_updates(n, x, state, skip, accept));
                here(irregular_tests);
            }
        }
        cmp(n, 256);
        auto direct = branch(0x82);
        if (!fixed)
            mov(cx, count);
        auto sample = bytes.size();
        for (int j = 0; j < 8; ++j)
            step(j);
        add(ax, 8);
        cmp(ax, 16);
        resolve(branch(0x82), sample);
        if (fixed)
            cmp(count, *fixed + 6);
        else {
            rr(0x29, cx, count);
            cmp(cx, -6);
        }
        auto sparse = branch(fixed ? 0x8c : 0x8f);
        here(small);
        groups_of(n, ax, cx, 8, [&] {
            for (int j = 0; j < 8; ++j)
                step(j);
        });
        remainders.push_back(branch(0));
        remainders.push_back(intermittent<false>(n, x, state, skip, accept, {direct, sparse}));
        for (auto jump : remainders)
            here(jump);
        remainder(n, ax, [&] { step(0); });
        for (auto jump : exits)
            here(jump);
        return seek;
    }
};
} // namespace hap::x64::loops

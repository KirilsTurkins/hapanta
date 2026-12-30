#pragma once
#include "x64/loops/spans.hpp"

namespace hap::x64::loops {
class Powers : public Spans {
    // R10 is the original column, R8 its length. R11 is the current
    // state, and R9 counts applications still to perform.
    void advance() {
        rr(0x39, r11, r8);
        reject(0x83);
        operand(0x63, r11, r10, 0, r11, 2, true);
    }
    // A long orbit eventually repeats if every visited index is
    // defined. Checkpoints after 1, 2, 4, ... steps need constant space.
    // Once a period is known, only the remainder needs evaluation.
    void periodic(std::vector<size_t>& exits) {
        imm(ax, 1);
        auto checkpoint = bytes.size();
        mov(cx, r11);
        zero(dx);
        auto again = bytes.size();
        advance();
        sub(r9, 1);
        exits.push_back(branch(0x84));
        add(dx, 1);
        rr(0x39, cx, r11);
        auto repeat = branch(0x84);
        rr(0x39, dx, ax);
        resolve(branch(0x82), again);
        rr(0x01, ax, ax);
        resolve(branch(0), checkpoint);
        here(repeat);
        mov(cx, dx);
        mov(ax, r9);
        zero(dx);
        emit({0x48, 0xf7, 0xf1}); // div rcx
        mov(r9, dx);
        rr(0x85, r9, r9);
        exits.push_back(branch(0x84));
    }
    // A closed map has no invalid successor. The unsigned maximum
    // covers negative inputs as well. If a disjoint component fails,
    // a checked traversal can still return the requested result.
    void closed(std::vector<size_t>& checked, bool packed) {
        wide = true;
        zero(ax);
        regop(0xef, 1, 2, 2, 2);
        regop(0xef, 1, 3, 3, 3);
        groups_of(r8, ax, cx, 16, [&] {
            for (unsigned j = 0; j < 2; ++j) {
                Pack::load(j, {r10, ax, 2, j * 32, {}});
                instruction(2, 0x3f, false, 2 + j, 2 + j, j);
            }
            if (packed) {
                instruction(2, 0x2b, false, 0, 0, 1);
                instruction(3, 0x00, true, 0, 0, 0);
                byte(0xd8);
                Pack::store(0, {si, ax, 1, 0, {}});
            }
        });
        instruction(2, 0x3f, false, 2, 2, 3);
        horizontal32(dx, 2, 0x3f);
        wide = false;
        rr(0x39, dx, r8);
        checked.push_back(branch(0x83));
        remainder(r8, ax, [&] {
            load32(dx, r10, 0, ax, 2);
            rr(0x39, dx, r8);
            checked.push_back(branch(0x83));
            if (packed) {
                byte(0x66);
                operand(0x89, dx, si, 0, ax, 1);
            }
        });
    }
    // The width proof belongs to the underlying allocation. A slice
    // must compare it to its own (possibly smaller) logical extent.
    void require_closed(int32_t input, std::vector<size_t>& checked) {
        operand(0x3b, r8, ports, upper(input));
        auto proved = branch(0x87);
        closed(checked, false);
        here(proved);
    }
    void square() {
        // Compute f(f(i)) for sixteen independent starts. Each result
        // is known to fit in an unsigned word. VPACKUSDW works in
        // halves, so restore logical order before storing the table.
        wide = true;
        zero(ax);
        groups_of(r8, ax, cx, 16, [&] {
            for (unsigned j = 0; j < 2; ++j) {
                Pack::load(j, {r10, ax, 2, j * 32, {}});
                regop(0x76, 1, 4 + j, 4 + j, 4 + j);
                Memory src{r10, int(j), 2, 0, {}};
                prefix(1, 4 + j, &src, 2, false, 2 + j);
                byte(0x92);
                modrm(2 + j, src);
            }
            instruction(2, 0x2b, false, 2, 2, 3);
            instruction(3, 0x00, true, 2, 0, 2);
            byte(0xd8);
            Pack::store(2, {si, ax, 1, 0, {}});
        });
        wide = false;
        remainder(r8, ax, [&] {
            load32(dx, r10, 0, ax, 2);
            load32(dx, r10, 0, dx, 2);
            byte(0x66);
            operand(0x89, dx, si, 0, ax, 1);
        });
    }
    // At depth t the auxiliary registers contain f^t(j). If the
    // requested path reaches j with at least t applications to go,
    // substitution advances it by exactly t. Independent loads can
    // run concurrently even though each path is serial.
    void parallel_prefix(bool packed) {
        constexpr Reg heads[] = {ax, cx, dx, bx, di, bp};
        static_assert(std::size(heads) <= 128);
        cmp(r8, 128);
        auto tiny = branch(0x82);
        size_t distant{};
        if (!packed) {
            cmp(r8, int32_t(data_cache / 4));
            distant = branch(0x87);
        }
        auto phase = bytes.size();
        for (unsigned j = 0; j < std::size(heads); ++j)
            imm(heads[j], j);
        // R8 = t, R9 = remaining - t. Before advancing, this
        // difference is at least two. A jump is always legal.
        zero(r8);
        auto top = bytes.size();
        follow(r11, packed);
        for (auto r : heads)
            follow(r, packed);
        add(r8, 1);
        sub(r9, 2);
        cmp(r11, int(std::size(heads)));
        auto meet = branch(0x82);
        auto check = bytes.size();
        cmp(r9, 2);
        resolve(branch(0x8d), top);
        rr(0x01, r9, r8);
        // A fresh start can still shorten the suffix. Each phase
        // leaves at most ceil(starting length / 2) applications.
        cmp(r9, 128);
        resolve(branch(0x83), phase);
        auto tail = branch(0);
        here(meet);
        mov(r12, r11);
        mov(r11, heads[0]);
        for (unsigned j = 1; j < std::size(heads); ++j) {
            cmp(r12, int(j));
            rex(false, r11, heads[j]);
            emit({0x0f, 0x44});
            byte(0xc0 | ((r11 & 7) << 3) | (heads[j] & 7));
        }
        rr(0x29, r9, r8);
        resolve(branch(0), check);
        here(tail);
        here(tiny);
        if (!packed)
            here(distant);
    }
    void follow(Reg r, bool packed) {
        if (packed) {
            rex(false, r, si, r);
            emit({0x0f, 0xb7});
            address(r, si, 0, r, 1);
        } else
            load32(r, r10, 0, r, 2);
    }
    void chain(bool packed) {
        if (data_cache)
            parallel_prefix(packed);
        auto step = [&] { follow(r11, packed); };
        zero(ax);
        groups_of(r9, ax, cx, 16, [&] {
            for (int j = 0; j < 16; ++j)
                step();
        });
        remainder(r9, ax, step);
    }

  protected:
    explicit Powers(obj::Image& os) : Spans(os) {}
    void successor_power(int32_t input, int32_t work) {
        std::vector<size_t> exits, checked;
        mov(r9, cx);
        mov(r11, dx);
        cmp(r9, int32_t(loop::fuel));
        reject(0x87);
        rr(0x85, r9, r9);
        exits.push_back(branch(0x84));
        load(r8, ports, input + 8);
        load(r10, ports, input);
        rr(0x39, r11, r8);
        reject(0x83);
        lea(ax, r8, 0, r8, 1);
        rr(0x39, r9, ax);
        auto short_orbit = branch(0x82);
        periodic(exits);
        here(short_orbit);
        if (vex) {
            // Validate the column only if the traversal amortizes it.
            mov(ax, r9);
            shift(ax, 4, 2);
            rr(0x39, ax, r8);
            checked.push_back(branch(0x82));
            if (data_cache) {
                cmp(r8, int32_t(std::min(65536u, data_cache / 2)));
                auto large = branch(0x87);
                lea(ax, r8, 0, r8);
                operand(0x3b, ax, ports, work + 8, none, 0, true);
                auto small = branch(0x87);
                lea(ax, r9, 0, r9);
                rr(0x39, ax, r8);
                auto brief = branch(0x82);
                load(si, ports, work);
                // The extra indexed pass pays for itself only for a
                // long traversal. Shorter ones can still fit by using
                // a word per successor while validating the map.
                lea(ax, r8, 0, r8);
                rr(0x39, r9, ax);
                auto single = branch(0x82);
                require_closed(input, checked);
                square();
                shift(r9, 5, 1);
                auto ready = branch(0x83);
                load32(r11, r10, 0, r11, 2);
                auto odd = branch(0);
                here(single);
                closed(checked, true);
                here(odd);
                here(ready);
                chain(true);
                exits.push_back(branch(0));
                here(large);
                here(small);
                here(brief);
            }
            require_closed(input, checked);
            chain(false);
            exits.push_back(branch(0));
        }
        for (auto j : checked)
            here(j);
        auto again = bytes.size();
        advance();
        sub(r9, 1);
        resolve(branch(0x85), again);
        for (auto j : exits)
            here(j);
        mov(ax, r11);
    }
};
} // namespace hap::x64::loops

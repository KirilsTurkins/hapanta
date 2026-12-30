#pragma once
#include "x64/loops/tiles.hpp"

namespace hap::x64::loops {
class Histograms : public Tiles {
    // Each 128-bit lane contains one complete input row. Arrange the
    // requested digits into key, class, bin, value and optional factor.
    // Unused byte positions contribute zero even for short fields.
    void layout(const ir::DigitGroups& q) {
        obj::Bytes order(16, 0x80);
        auto field = [&](ir::Digits d, unsigned stop) {
            for (unsigned j = 0; j < d.width; ++j)
                order[stop - d.width + j] = uint8_t(d.first + j);
        };
        field(q.group, 2);
        field(q.category, 4);
        field(q.bin, 6);
        field(q.value, 12);
        field(q.factor, 16);
        auto high = order;
        order.insert(order.end(), high.begin(), high.end());
        Pack::load(7, Memory::constant(image.constant(order, 32)));
        constant(6, [&](unsigned) { return 0x01010101u * q.bias; });
        constant(8, [](unsigned) { return 0x09090909u; });
        constant(9, [](unsigned) { return 0x010a010au; });
        constant(10, [&](unsigned i) {
            if (i % 4 == 0)
                return 0xffff0000u | (q.groups - 1);
            if (i % 4 == 1)
                return 0xffff0000u | (q.bins - 1);
            return UINT32_MAX;
        });
        constant(11, [&](unsigned i) { return i % 4 == 0 ? ((q.classes - 1) << 16) | 65535u : UINT32_MAX; });
        constant(12, [&](unsigned i) {
            if (i % 4 == 0)
                return q.classes * q.bins | (q.bins << 16);
            return i % 4 == 1 ? 1u : 0x00010064u;
        });
    }
    void increment(unsigned src, unsigned bits) {
        // Extract the flat bucket number and amount. Every index was
        // checked before this first use as an address.
        regop(0x7e, 1, src, 0, ax);
        instruction(3, 0x16, false, src, 0, dx);
        byte(2);
        shift(dx, 4, bits);
        add(dx, 1);
        operand(0x01, dx, r11, 0, ax, 3, true);
    }
    void batch(const ir::DigitGroups& q, std::vector<size_t>& miss) {
        bool pair = wide;
        regop(0xf8, 1, 0, 0, 6); // vpsubb
        instruction(2, 0x00, false, 0, 0, 7);
        regop(0xd8, 1, 1, 0, 8);              // vpsubusb, nonzero if any digit exceeds nine
        instruction(2, 0x04, false, 0, 0, 9); // vpmaddubsw
        regop(0xd9, 1, 2, 0, 10);             // vpsubusw, check both keys
        regop(0xeb, 1, 1, 1, 2);
        instruction(2, 0x17, false, 1, 0, 1);
        miss.push_back(branch(0x85));
        instruction(2, 0x3a, false, 0, 0, 11); // equivalent final categories
        regop(0xf5, 1, 0, 0, 12);
        shuffle(1, 0, 0xb1);
        regop(0xfe, 1, 2, 0, 1); // sum the two parts of the destination
        if (q.factor.width)
            instruction(2, 0x40, false, 0, 0, 1);
        instruction(3, 0x02, false, 2, 2, 0);
        byte(0x44);
        if (pair) {
            instruction(3, 0x39, false, 2, 0, 3);
            byte(1);
        }
        wide = false;
        increment(2, q.shift());
        if (pair)
            increment(3, q.shift());
    }

  protected:
    explicit Histograms(obj::Image& os) : Tiles(os) {}
    void joint(const ir::DigitGroups& q, int32_t work) {
        if (!vex)
            return;
        std::vector<size_t> miss;
        mov(ax, r8);
        zero(dx);
        imm(cx, q.stride);
        emit({0xf7, 0xf1}); // div ecx, only complete rows
        mov(r8, ax);
        cmp(r8, 32);
        miss.push_back(branch(0x82));
        cmp(r8, int32_t(1u << q.shift()));
        miss.push_back(branch(0x83));
        load(r11, ports, work);
        wide = true;
        layout(q);
        int32_t step = int32_t(q.stride);
        auto top = bytes.size();
        wide = false;
        Pack::load(0, {r10, -1, 0, 0, {}});
        wide = true;
        Memory high{r10, -1, 0, q.stride, {}};
        prefix(1, 0, &high, 3, false, 0);
        byte(0x38); // vinserti128
        modrm(0, high);
        byte(1);
        batch(q, miss);
        add(r10, 2 * step);
        sub(r8, 2);
        // Need sixteen readable bytes starting at the second row.
        cmp(r8, 2 + 15 / step);
        resolve(branch(0x83), top);
        rr(0x85, r8, r8);
        auto none_left = branch(0x84);
        // At least sixteen bytes precede the remaining rows. Read
        // back from each row end so the last load cannot overrun.
        auto tail = bytes.size();
        lea(cx, r10, step - 16);
        Pack::load(0, {cx, -1, 0, 0, {}});
        if (step < 16) {
            regop(0x73, 1, 3, 0, 0);
            byte(unsigned(16 - step));
        }
        batch(q, miss);
        add(r10, step);
        sub(r8, 1);
        resolve(branch(0x85), tail);
        here(none_left);
        imm(r9, 1);
        for (auto j : miss)
            here(j);
    }
};
} // namespace hap::x64::loops

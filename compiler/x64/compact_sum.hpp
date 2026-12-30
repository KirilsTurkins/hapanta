#pragma once

#include "common/reduction_input.hpp"
#include "x64/int_pack.hpp"

#include <cstddef>

namespace hap::x64 {
// A bounded sum can accept an immutable column of unsigned bytes or
// words without a temporary vector of dwords. Leave the logical count
// in RCX and the lane totals in YMM0 for the normal polynomial finish.
class CompactSum : public IntPack {
    static constexpr auto width_offset = uint8_t(offsetof(rt::ReductionInput, width));
    static_assert(offsetof(rt::ReductionInput, upper) == 0);

    void accumulate_narrow(unsigned shift, unsigned offset, unsigned accumulator) {
        const Memory source{2, 0, shift, offset, {}};
        const auto temp = 2 + accumulator;
        if (!shift) {
            // Sum each group of eight unsigned bytes against zero.
            // The high dword of every VPSADBW result is zero.
            memop(0xf6, 1, temp, 4, source);
        } else {
            // Widen unsigned words before accumulating. Signed word
            // products would misread values above 32767.
            prefix(1, 0, &source, 2, false, temp);
            byte(0x33); // vpmovzxwd ymm, m128
            modrm(temp, source);
        }
        regop(0xfe, 1, accumulator, accumulator, temp);
    }

    void narrow_loop(unsigned shift, unsigned vectors) {
        const unsigned lanes = shift ? 8 : 32;
        const auto group = lanes * vectors;
        compare(group);
        const auto short_input = branch(0x82);
        const auto head = bytes.size();
        for (unsigned j = 0; j < vectors; ++j)
            accumulate_narrow(shift, j * (lanes << shift), j % 2);
        add_index(group);
        decrement(group);
        compare(group);
        resolve(branch(0x83), head);
        here(short_input);
    }

    void narrow_sum(unsigned shift, size_t finish_sum) {
        emit({0x4c, 0x89, 0xc9, 0x31, 0xc0}); // rcx=count, rax=index
        regop(0xef, 1, 0, 0, 0);
        regop(0xef, 1, 1, 1, 1);
        if (!shift)
            regop(0xef, 1, 4, 4, 4);
        narrow_loop(shift, shift ? 8u : 4u);
        regop(0xfe, 1, 0, 0, 1);
        narrow_loop(shift, 1);
        emit({0x4d, 0x85, 0xc9});
        resolve(branch(0x84), finish_sum);
        const auto last = bytes.size();
        emit({0x44, 0x0f, uint8_t(shift ? 0xb7 : 0xb6), 0x1c,
              uint8_t(shift ? 0x42 : 0x02)}); // movzx r11d,[rdx+rax*width]
        emit({0xc4, 0xc1, 0x79, 0x6e, 0xd3}); // vmovd xmm2,r11d
        regop(0xfe, 1, 0, 0, 2);
        add_index(1);
        decrement(1);
        resolve(branch(0x85), last);
        resolve(branch(0), finish_sum);
    }

  protected:
    explicit CompactSum(obj::Image& os) : IntPack(os) {}

    size_t narrow_input() {
        emit({0x48, 0x85, 0xc9}); // a null bound still selects full width
        const auto plain = branch(0x84);
        emit({0x83, 0x79, width_offset, 4});
        const auto narrow = branch(0x85);
        here(plain);
        return narrow;
    }

    size_t check_limit(const std::string& table) {
        emit({0x8b, 0x01, 0x83, 0xc8, 1, 0x0f, 0xbd, 0xc0, 0x4c, 0x8d, 0x1d});
        ref(table);
        emit({0x41, 0x8b, 0x04, 0x83, 0x49, 0x39, 0xc1}); // cmp r9, length limit
        return branch(0x87);
    }

    void narrow_sums(const std::string& table, size_t finish_sum, size_t decline, bool constant) {
        // A failed length proof must never enter a full-width load.
        // Return to the caller, which still owns the original column.
        resolve(check_limit(table), decline);
        if (constant) {
            emit({0x4c, 0x89, 0xc9});
            resolve(branch(0), finish_sum);
            return;
        }
        // AVX2 is also available on every selected AVX-512 target.
        // VEX writes zero the high lanes before the shared collapse.
        wide = true;
        evex = false;
        emit({0x83, 0x79, width_offset, 1});
        auto bytes_input = branch(0x84);
        emit({0x83, 0x79, width_offset, 2});
        resolve(branch(0x85), decline);
        narrow_sum(1, finish_sum);
        here(bytes_input);
        narrow_sum(0, finish_sum);
    }
};
} // namespace hap::x64

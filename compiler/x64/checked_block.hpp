#pragma once

#include "x64/int_pack.hpp"

namespace hap::x64 {
// R10D is the last committed carry. All pack arithmetic is modular.
// Block proofs are local. A large term exits to exact vector prefixes,
// and a real overflow exits to the existing ordered scalar loop.
class CheckedBlock : public IntPack {
    void fold16() {
        instruction(3, 0x3b, true, 0, 0, 1);
        byte(1); // vextracti64x4 ymm1,zmm0,1
        evex = false;
        regop(0xfe, 1, 0, 0, 1);
        prefix(1, 0, nullptr, 3);
        emit({0x19, 0xc1, 1});
        wide = false;
        regop(0xfe, 1, 0, 0, 1);
        for (auto distance : {8u, 4u}) {
            regop(0x73, 1, 3, 1, 0);
            byte(distance);
            regop(0xfe, 1, 0, 0, 1);
        }
        emit({0xc5, 0xf9, 0x7e, 0xc1, 0x41, 0x01, 0xca}); // vmovd ecx,xmm0, add r10d,ecx
        evex = wide = true;
    }
    void test_signs(unsigned data, unsigned mask) {
        instruction(2, 0x27, false, 1, data, mask); // vptestmd k1,data,mask
        emit({0xc5, 0xf8, 0x98, 0xc9});             // kortestw k1,k1
    }
    // With |carry| <= 2^30 and every |x| < 2^30 / count, even
    // the most extreme ordered prefix is representable in i32.
    void bounded(unsigned count) {
        compare(count);
        const auto few = branch(0x82);
        constant(27, [&](unsigned) { return 0u - ((1u << 30) / count); });
        const auto head = bytes.size();
        emit({0x41, 0x8d, 0x8a});
        word(0x40000000);
        emit({0x85, 0xc9});
        const auto carry = branch(0x88);
        for (unsigned i = 0; i < count / 16; ++i) {
            const auto part = i % 4;
            const auto term = i < 4 ? part : 4;
            const auto magnitude = i < 4 ? 16 + part : 5;
            load(term, mem(2, i * 64));
            instruction(2, 0x1e, false, magnitude, 0, term); // vpabsd, INT_MIN keeps bit 31
            if (i >= 4) {
                regop(0xfe, 1, part, part, term);
                regop(0xeb, 1, 16 + part, 16 + part, magnitude);
            }
        }
        logic(16, 17, 18, 0xfe);
        regop(0xeb, 1, 16, 16, 19);
        test_signs(16, 27);
        const auto term = branch(0x85);
        regop(0xfe, 1, 0, 0, 1);
        regop(0xfe, 1, 2, 2, 3);
        regop(0xfe, 1, 0, 0, 2);
        fold16();
        add_index(count);
        decrement(count);
        compare(count);
        resolve(branch(0x83), head);
        here(term);
        here(carry);
        here(few);
    }
    void align_dwords(unsigned dst, unsigned high, unsigned low, unsigned shift) {
        instruction(3, 0x03, false, dst, high, low);
        byte(shift);
    }
    void prefixes16(bool scan) {
        compare(64);
        const auto few = branch(0x82);
        constant(26, [](unsigned) { return 15u; });
        constant(27, [](unsigned) { return 0x80000000u; });
        regop(0xef, 1, 25, 25, 25);
        emit({0xc4, 0xc1, 0x79, 0x6e, 0xda}); // vmovd xmm3,r10d
        instruction(2, 0x58, false, 3, 0, 3); // vpbroadcastd zmm3,xmm3
        const auto start = bytes.size();
        copy(4, 3);
        for (unsigned i = 0; i < 4; ++i) {
            const auto x = 16 + i, p = 20 + i;
            load(x, mem(2, i * 64));
            for (unsigned step : {1u, 2u, 4u, 8u}) {
                const auto local = step == 1 ? x : p;
                align_dwords(1, local, 25, 16 - step);
                regop(0xfe, 1, p, local, 1);
            }
            // Broadcast the local total independently of earlier packs.
            instruction(2, 0x36, false, 2, 26, p);
            regop(0xfe, 1, p, p, 4);
            regop(0xfe, 1, 4, 4, 2);
            // prev = [carry,p0,...,p14]. The sign at a lane is set iff
            // x and prev have the same sign but p has the opposite sign.
            align_dwords(1, p, i ? p - 1 : 3, 15);
            logic(x, p, 1, 0x24);
        }
        logic(16, 17, 18, 0xfe);
        regop(0xeb, 1, 16, 16, 19);
        test_signs(16, 27);
        const auto overflow = branch(0x85);
        if (scan)
            for (unsigned i = 0; i < 4; ++i)
                store(20 + i, mem(8, i * 64));
        copy(3, 4);
        add_index(64);
        decrement(64);
        compare(64);
        resolve(branch(0x83), start);
        here(overflow);
        emit({0xc5, 0xf9, 0x7e, 0xd9, 0x41, 0x89, 0xca}); // vmovd ecx,xmm3, mov r10d,ecx
        here(few);
    }

  protected:
    explicit CheckedBlock(obj::Image& os) : IntPack(os) {}
    void blocks16(bool scan) {
        if (!scan) {
            bounded(256);
            bounded(64);
        }
        prefixes16(scan);
        evex = wide = false;
        clear_high();
    }
};
} // namespace hap::x64

#pragma once

#include "x64/encoder.hpp"
#include "ir/program.hpp"
#include <bit>

namespace hap::x64 {
// Memory operand [base + index * element_size + displacement], or RIP data.
// Only the caller-saved GPR subset is used in numerical leaf kernels.
struct Memory {
    unsigned base = 0;
    int index = -1;
    unsigned scale = 0;
    unsigned disp = 0;
    std::string rip;
    static Memory constant(std::string name) {
        return {0, -1, 0, 0, std::move(name)};
    }
    static Memory stack(unsigned offset) {
        return {4, -1, 0, offset, {}};
    }
};

class Pack : public Encoder {
  protected:
    bool vex = false;
    bool wide = false;
    bool evex = false;
    bool scalar = false;
    bool fp64 = false;

    explicit Pack(obj::Image& os) : Encoder(os) {}
    unsigned size() const {
        return fp64 ? 8 : 4;
    }
    unsigned pp() const {
        return (scalar ? 2u : 0u) + unsigned(fp64);
    }
    Memory mem(unsigned base, unsigned offset = 0) const {
        return {base, 0, fp64 ? 3u : 2u, offset, {}};
    }
    void modrm(unsigned reg, const Memory& m, unsigned tuple = 64) {
        reg &= 7u;
        if (!m.rip.empty()) {
            byte((reg << 3) | 5);
            ref(m.rip);
            return;
        }
        const unsigned base = m.base & 7;
        // EVEX disp8 counts full vectors (or scalar broadcast tuples). An
        // unaligned window offset must use the unscaled disp32 form.
        const auto scale = int32_t(evex ? tuple : 1);
        const auto displacement = std::bit_cast<int32_t>(uint32_t(m.disp));
        const auto scaled = displacement / scale;
        const bool short_disp = displacement % scale == 0 && scaled >= -128 && scaled < 128;
        unsigned mod = !m.disp && base != 5 ? 0 : short_disp ? 1 : 2;
        const bool sib = m.index >= 0 || base == 4;
        byte((mod << 6) | (reg << 3) | (sib ? 4u : base));
        if (sib)
            byte((m.scale << 6) | ((m.index < 0 ? 4u : unsigned(m.index) & 7) << 3) | base);
        if (mod == 1)
            byte(uint8_t(scaled));
        if (mod == 2)
            word(m.disp);
    }
    // VEX.vvvv specifies the first input in a three-address operation.
    // Reserved fields are passed as zero, before inversion.
    void prefix(unsigned mandatory, unsigned src, const Memory* m = nullptr, unsigned map = 1, bool w = false,
                unsigned dst = 0, unsigned rm = 0, unsigned mask = 0) {
        // The B field extends a base or a register operand. R extends
        // the ModRM.reg field, including the source of a store.
        const bool b = m ? m->base >= 8 : (rm & 8u) != 0;
        const bool r = (dst & 8u) != 0;
        const bool x = m && m->index >= 8;
        if (evex) {
            // In a register operand, EVEX.X extends rm to bit 4. In a
            // memory operand it extends the SIB index instead. R' and V'
            // independently address the high bank of volatile vectors.
            const auto extensions =
                (r ? 0x80 : 0) | (dst & 16u ? 0x10 : 0) | (x || (rm & 16u) ? 0x40 : 0) | (b ? 0x20 : 0);
            byte(0x62);
            byte((0xf0 ^ extensions) | map);
            byte((w || fp64 ? 0x80 : 0) | ((~src & 15u) << 3) | 4u | mandatory);
            byte(0x40u | (src & 16u ? 0u : 8u) | mask);
        } else if (vex) {
            const auto payload = ((~src & 15u) << 3) | (wide ? 4u : 0u) | mandatory;
            if (!x && !b && map == 1 && !w) {
                byte(0xc5);
                byte((r ? 0 : 0x80) | payload);
            } else {
                byte(0xc4);
                byte((r ? 0 : 0x80) | (x ? 0 : 0x40) | (b ? 0 : 0x20) | map);
                byte((w ? 0x80 : 0) | payload);
            }
        } else {
            if (mandatory)
                byte(mandatory == 1 ? 0x66 : mandatory == 2 ? 0xf3 : 0xf2);
            if (b || x || w || r)
                byte(0x40 | (w ? 8 : 0) | (r ? 4 : 0) | (x ? 2 : 0) | unsigned(b));
            byte(0x0f);
            if (map != 1)
                byte(map == 2 ? 0x38 : 0x3a);
        }
    }
    void regop(unsigned op, unsigned mandatory, unsigned dst, unsigned a, unsigned b, unsigned mask = 0) {
        if (evex && op == 0x57) {
            op = 0xef;
            mandatory = 1;
        }
        prefix(mandatory, a, nullptr, 1, false, dst, b, mask);
        byte(op);
        byte(0xc0 | ((dst & 7u) << 3) | (b & 7u));
    }
    void memop(unsigned op, unsigned mandatory, unsigned dst, unsigned a, const Memory& m,
               unsigned mask = 0) {
        if (evex && (op == 0x57 || op == 0x54)) {
            op = op == 0x57 ? 0xef : 0xdb;
            mandatory = 1;
        }
        prefix(mandatory, a, &m, 1, false, dst, 0, mask);
        byte(op);
        modrm(dst, m);
    }
    void copy(unsigned dst, unsigned src) {
        if (dst != src)
            regop(0x28, evex && fp64 ? 1u : 0u, dst, 0, src);
    }
    void load(unsigned dst, const Memory& m) {
        memop(0x10, pp(), dst, 0, m);
    }
    void store(unsigned src, const Memory& m) {
        memop(0x11, pp(), src, 0, m);
    }
    void replicate(unsigned dst, const Memory& item) {
        if (wide) {
            prefix(1, 0, &item, 2, false, dst);
            byte(fp64 ? 0x19 : 0x18); // vbroadcastsd / vbroadcastss
            modrm(dst, item);
        } else {
            memop(0x10, fp64 ? 3 : 2, dst, 0, item);
            if (!scalar) {
                if (fp64)
                    regop(0x14, 1, dst, dst, dst);
                else {
                    regop(0xc6, 0, dst, dst, dst);
                    byte(0);
                }
            }
        }
    }
    void low_mask() {
        // K1 = (1 << CL) - 1. Clobbers R11, works with AVX-512F.
        emit({0x41, 0xbb, 0x01, 0, 0, 0, 0x41, 0xd3, 0xe3, 0x41, 0xff, 0xcb});
        emit({0xc4, 0xc1, 0x78, 0x92, 0xcb}); // kmovw k1, r11d
    }
    void add_index(unsigned count) {
        if (count < 128) {
            emit({0x48, 0x83, 0xc0});
            byte(count);
        } else {
            emit({0x48, 0x05});
            word(count);
        }
    }
    void decrement(unsigned count) {
        if (count < 128) {
            emit({0x49, 0x83, 0xe9});
            byte(count);
        } else {
            emit({0x49, 0x81, 0xe9});
            word(count);
        }
    }
    void compare(unsigned count) {
        if (count < 128) {
            emit({0x49, 0x83, 0xf9});
            byte(count);
        } else {
            emit({0x49, 0x81, 0xf9});
            word(count);
        }
    }
    void clear_high() {
        if (vex)
            emit({0xc5, 0xf8, 0x77});
    }
};
} // namespace hap::x64

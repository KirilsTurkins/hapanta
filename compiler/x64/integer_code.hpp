#pragma once
#include "x64/int_pack.hpp"

#include <algorithm>
#include <bit>

namespace hap::x64 {
// Integer leaf programs use the same branch relaxation and Windows
// frame metadata as the array emitters. GP register numbers follow the
// ModRM encodings. RSP may be a base, never a scaled index.
class IntegerCode : public IntPack {
    std::vector<obj::RegisterSave> saves;
    size_t entry = 0;
    unsigned allocation = 0;
    uint8_t end = 0;
    std::string symbol;

  protected:
    enum Reg : unsigned { ax, cx, dx, bx, sp, bp, si, di, r8, r9, r10, r11, r12, r13, r14, r15, none };
    explicit IntegerCode(obj::Image& os) : IntPack(os) {}
    using Pack::load;
    using Pack::store;

    void rex(bool word64, unsigned reg, unsigned rm, unsigned index = 0, bool force = false) {
        const auto flags = (word64 ? 8u : 0u) | ((reg & 8) >> 1) | ((index & 8) >> 2) | ((rm & 8) >> 3);
        if (flags || force)
            byte(0x40 | flags);
    }
    void rr(unsigned op, Reg dst, Reg src, bool word64 = true) {
        rex(word64, src, dst);
        byte(op);
        byte(0xc0 | ((src & 7) << 3) | (dst & 7));
    }
    void mov(Reg dst, Reg src) {
        if (dst != src)
            rr(0x89, dst, src);
    }
    void zero(Reg dst) {
        rr(0x31, dst, dst, false);
    }
    void imm(Reg dst, uint64_t value) {
        rex(value > UINT32_MAX, 0, dst);
        byte(0xb8 + (dst & 7));
        word(uint32_t(value));
        if (value > UINT32_MAX)
            word(uint32_t(value >> 32));
    }
    void arithmetic(unsigned op, Reg dst, int32_t value) {
        const bool small = value >= -128 && value <= 127;
        rex(true, 0, dst);
        byte(small ? 0x83 : 0x81);
        byte(0xc0 | (op << 3) | (dst & 7));
        if (small)
            byte(static_cast<uint8_t>(value));
        else
            word(static_cast<uint32_t>(value));
    }
    void add(Reg dst, int32_t value) {
        arithmetic(0, dst, value);
    }
    void sub(Reg dst, int32_t value) {
        arithmetic(5, dst, value);
    }
    void cmp(Reg dst, int32_t value) {
        arithmetic(7, dst, value);
    }
    void invert(Reg dst) {
        rex(true, 0, dst);
        emit({0xf7});
        byte(0xd0 + (dst & 7));
    }
    void bit0(Reg src) {
        rex(true, 0, src);
        emit({0x0f, 0xba});
        byte(0xe0 + (src & 7));
        byte(0);
    }
    void carry(Reg dst) {
        rex(false, 0, dst, 0, true);
        emit({0x0f, 0x92});
        byte(0xc0 + (dst & 7));
    }
    void address(unsigned reg, Reg base, int32_t displacement, Reg index = none, unsigned scale = 0) {
        if (index == sp || scale > 3 || base == none)
            throw std::logic_error("invalid integer address");
        const auto lo = base & 7;
        const auto mode = displacement == 0 && lo != 5                  ? 0
                          : displacement >= -128 && displacement <= 127 ? 1
                                                                        : 2;
        const auto sib = lo == 4 || index != none;
        byte((mode << 6) | ((reg & 7) << 3) | (sib ? 4 : lo));
        if (sib)
            byte((scale << 6) | ((index == none ? 4 : index & 7) << 3) | lo);
        if (mode == 1)
            byte(static_cast<uint8_t>(displacement));
        else if (mode == 2)
            word(static_cast<uint32_t>(displacement));
    }
    void load(Reg dst, Reg base, int32_t displacement = 0, Reg index = none, unsigned scale = 0) {
        rex(true, dst, base, index);
        byte(0x8b);
        address(dst, base, displacement, index, scale);
    }
    void store(Reg src, Reg base, int32_t displacement = 0, Reg index = none, unsigned scale = 0) {
        rex(true, src, base, index);
        byte(0x89);
        address(src, base, displacement, index, scale);
    }

    void operand(unsigned op, Reg r, Reg base, int32_t d = 0, Reg index = none, unsigned scale = 0,
                 bool word64 = false) {
        rex(word64, r, base, index);
        byte(op);
        address(r, base, d, index, scale);
    }
    void load32(Reg dst, Reg base, int32_t d = 0, Reg index = none, unsigned scale = 0) {
        operand(0x8b, dst, base, d, index, scale);
    }
    void store32(Reg src, Reg base, int32_t d = 0, Reg index = none, unsigned scale = 0) {
        operand(0x89, src, base, d, index, scale);
    }
    void lea(Reg dst, Reg base, int32_t d = 0, Reg index = none, unsigned scale = 0) {
        operand(0x8d, dst, base, d, index, scale, true);
    }
    void shift(Reg r, unsigned op, unsigned distance, bool word64 = true) {
        rex(word64, 0, r);
        byte(0xc1);
        byte(0xc0 | (op << 3) | (r & 7));
        byte(distance);
    }
    void enter(const std::string& name, const std::vector<Reg>& preserved, unsigned locals = 0,
               unsigned vectors = 0) {
        symbol = name;
        entry = start(name);
        const auto base = (locals + 7u) & ~7u;
        const auto integers = base + unsigned(preserved.size()) * 8;
        const auto aligned = (integers + 15u) & ~15u;
        const auto total = vectors > 6 ? aligned + 16 * (vectors - 6) : integers;
        allocation = ((total + 7u) & ~15u) + 8;
        adjust(allocation, true);
        end = uint8_t(bytes.size() - entry);
        for (auto r : preserved) {
            unsigned offset = base + unsigned(saves.size()) * 8;
            store(r, sp, int32_t(offset));
            saves.push_back({r, unsigned(bytes.size() - entry), offset, true});
        }
        for (unsigned r = 6; r < vectors; ++r) {
            auto offset = aligned + (r - 6) * 16;
            memop(0x7f, 2, r, 0, Memory::stack(offset));
            saves.push_back({r, unsigned(bytes.size() - entry), offset});
        }
    }
    size_t leave() {
        for (auto it = saves.rbegin(); it != saves.rend(); ++it)
            if (it->integer)
                load(Reg(it->reg), sp, int32_t(it->offset));
            else
                memop(0x6f, 2, it->reg, 0, Memory::stack(it->offset));
        adjust(allocation, false);
        byte(0xc3);
        finish();
        const auto length = bytes.size() - entry;
        image.frame(symbol, length, end, allocation, saves);
        saves.clear();
        return length;
    }
};
} // namespace hap::x64

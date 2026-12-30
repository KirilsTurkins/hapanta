#pragma once

#include "x64/byte_class.hpp"
#include "x64/pack.hpp"

namespace hap::x64 {
// Scalar thresholds, cyclic intervals and full truth tables share
// the same vector comparison in block and whole-span kernels.
class ByteCondition : public Pack {
  protected:
    using P = ir::Predicate;
    const ir::Kernel& k;
    const value_code::ByteClass* range = nullptr;
    const value_code::ByteBitmap* bits = nullptr;

    // Each low nibble selects one column of eight bits. PSHUFB clears
    // lanes with bit 7 set, so a second shuffle with bit 7 toggled
    // handles the other 128 values. Repeat constants per 128-bit lane.
    bool lower = false, upper = false;
    Memory lanes(unsigned value) {
        return Memory::constant(image.constant(obj::Bytes(32, static_cast<uint8_t>(value)), 32));
    }
    void tables() {
        obj::Bytes low(32), high(32), powers(32);
        for (unsigned x = 0; x < 256; ++x) {
            if (!((*bits)[x / 8] & (1u << (x % 8))))
                continue;
            const auto column = x % 16;
            auto& table = x < 128 ? low : high;
            table[column] |= static_cast<uint8_t>(1u << ((x >> 4) % 8));
            table[column + 16] = table[column];
            (x < 128 ? lower : upper) = true;
        }
        for (unsigned i = 0; i < 32; ++i)
            powers[i] = static_cast<uint8_t>(1u << (i % 8));
        if (lower)
            memop(0x6f, 2, 3, 0, Memory::constant(image.constant(low, 32)));
        if (upper)
            memop(0x6f, 2, 4, 0, Memory::constant(image.constant(high, 32)));
        memop(0x6f, 2, 5, 0, Memory::constant(image.constant(powers, 32)));
    }
    void shuffle(unsigned dst, unsigned table, unsigned index) {
        prefix(1, table, nullptr, 2, false, dst, index);
        emit({0x00, static_cast<uint8_t>(0xc0 | (dst << 3) | index)}); // vpshufb
    }
    void lookup(const Memory& data) {
        if (!lower && !upper) {
            regop(0xef, 1, 0, 0, 0);
            return;
        }
        memop(0x6f, 2, 0, 0, data);
        prefix(1, 1);
        emit({0x71, 0xd0, 4});           // vpsrlw ymm1,ymm0,4
        memop(0xdb, 1, 1, 1, lanes(15)); // remove the adjacent byte's bits
        shuffle(1, 5, 1);
        if (lower)
            shuffle(upper ? 2 : 0, 3, 0);
        if (upper) {
            memop(0xef, 1, 0, 0, lanes(128));
            shuffle(0, 4, 0);
            if (lower)
                regop(0xeb, 1, 0, 0, 2);
        }
        regop(0xdb, 1, 0, 0, 1);
        regop(0x74, 1, 0, 0, 1); // compare selected bit with its one-hot mask
    }
    void broadcast() {
        if (bits) {
            tables();
            return;
        }
        if (range) {
            // MOVDQU also works for unaligned constants on SSE2 hosts.
            auto splat = [&](unsigned reg, unsigned n) { memop(0x6f, 2, reg, 0, lanes(n)); };
            if (range->keep != 255)
                splat(1, range->keep);
            splat(2, range->first + (range->length == 1 ? 0 : 128));
            if (range->length != 1)
                splat(3, range->length + 127);
            return;
        }
        if (vex) {
            Memory item{1, -1, 0, 0, {}};
            prefix(1, 0, &item, 2, false, 1);
            byte(0x78);
            modrm(1, item); // vpbroadcastb [rcx]
        } else {
            emit({0x0f, 0xb6, 0x01, 0x69, 0xc0, 1, 1, 1, 1}); // movzx eax,[rcx] then replicate
            emit({0x66, 0x0f, 0x6e, 0xc8, 0x66, 0x0f, 0x70, 0xc9, 0});
        }
    }
    bool compare_bytes(const Memory& data) {
        if (bits) {
            lookup(data);
            return false;
        }
        if (range) {
            memop(0x6f, 2, 0, 0, data);
            if (range->keep != 255)
                regop(0xdb, 1, 0, 0, 1); // pand
            if (range->length == 1) {
                regop(0x74, 1, 0, 0, 2); // pcmpeqb
                return false;
            }
            // Move the low endpoint to -128, then invert the bits
            // outside the interval after the unsigned mask extraction.
            regop(0xf8, 1, 0, 0, 2); // psubb
            regop(0x64, 1, 0, 0, 3); // pcmpgtb
            return true;
        }
        const auto test = k.predicate;
        const bool same = test == P::equal || test == P::ne;
        const bool inverse = test == P::ne || test == P::lt || test == P::gt;
        // min(x,t)==t iff x>=t. max(x,t)==t iff x<=t, unsigned.
        unsigned compare = same ? 0x74 : (test == P::ge || test == P::lt) ? 0xda : 0xde;
        if (vex)
            memop(compare, 1, 0, 1, data);
        else {
            memop(0x6f, 2, 0, 0, data); // movdqu
            regop(compare, 1, 0, 0, 1);
        }
        if (!same)
            regop(0x74, 1, 0, 0, 1);
        return inverse;
    }
    void mask(bool offset, bool negate = false) {
        const auto inverse = compare_bytes(Memory{2, offset ? 1 : -1, 0, 0, {}}) != negate;
        prefix(1, 0, nullptr, 1, false, offset ? 8u : 0u);
        emit({0xd7, 0xc0}); // pmovmskb eax or r8d
        if (!inverse)
            return;
        if (offset)
            byte(0x41);
        if (wide)
            emit({0xf7, 0xd0}); // not
        else
            emit({0x81, 0xf0, 0xff, 0xff, 0, 0}); // xor 0xffff
    }

  public:
    ByteCondition(obj::Image& os, const ir::Kernel& kernel, const value_code::ByteFilter* filter = nullptr)
        : Pack(os), k(kernel) {
        if (filter) {
            range = std::get_if<value_code::ByteClass>(&filter->pattern);
            bits = std::get_if<value_code::ByteBitmap>(&filter->pattern);
        }
    }
};
} // namespace hap::x64

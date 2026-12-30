#pragma once

#include "x64/pack.hpp"

namespace hap::x64 {
class IntPack : public Pack {
  protected:
    explicit IntPack(obj::Image& os) : Pack(os) {}
    void instruction(unsigned map, unsigned opcode, bool w, unsigned dst, unsigned a, unsigned b) {
        prefix(1, a, nullptr, map, w, dst, b);
        byte(opcode);
        byte(0xc0 | ((dst & 7) << 3) | (b & 7));
    }
    void logic(unsigned dst, unsigned a, unsigned b, unsigned table) {
        instruction(3, 0x25, false, dst, a, b);
        byte(table);
    }
    template <class F> void constant(unsigned dst, F value) {
        obj::Bytes data;
        for (unsigned j = 0; j < 16; ++j)
            obj::put32(data, value(j));
        load(dst, Memory::constant(image.constant(data, 64)));
    }
};
} // namespace hap::x64

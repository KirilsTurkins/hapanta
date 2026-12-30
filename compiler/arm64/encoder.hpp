#pragma once

#include "object/image.hpp"
#include <cstring>

namespace hap::arm64 {
// A64 instructions are fixed-width little-endian words. The assembler
// and linker never select instructions for the Hapanta program.
class Encoder {
  protected:
    obj::Image& image;
    obj::Bytes& code;
    using Fixup = obj::Fixup;
    using Area = obj::Area;
    explicit Encoder(obj::Image& out) : image(out), code(out[Area::text].bytes) {}

    size_t insn(uint32_t word) {
        const auto offset = code.size();
        obj::put32(code, word);
        return offset;
    }
    size_t start(const std::string& name, bool visible = false) {
        while (code.size() % 16)
            insn(0xd503201f); // nop
        image.define(name, Area::text, visible, true);
        return code.size();
    }
    void literal(unsigned rd, uint64_t bits) {
        // MOVZ defines the whole register. MOVK patches nonzero halfwords.
        bool initial = true;
        for (unsigned shift = 0; shift < 64; shift += 16) {
            const auto part = static_cast<uint32_t>(bits >> shift) & 0xffff;
            if (part || (shift == 48 && initial)) {
                insn((initial ? 0xd2800000 : 0xf2800000) | ((shift / 16) << 21) | (part << 5) | rd);
                initial = false;
            }
        }
    }
    void copy(unsigned rd, unsigned rn) {
        if (rd != rn)
            insn(0xaa0003e0 | (rn << 16) | rd);
    }
    void address(unsigned reg, const std::string& name) {
        image.reference(Area::text, name, Fixup::page21, 0x90000000 | reg);                 // adrp
        image.reference(Area::text, name, Fixup::pageoff12, 0x91000000 | (reg << 5) | reg); // add
    }
    void transfer(const std::string& name, bool link) {
        image.reference(Area::text, name, Fixup::branch26, link ? 0x94000000 : 0x14000000);
    }

    // Only the immediate bits change. Reject an unrepresentable branch
    // before object publication rather than truncating the displacement.
    void patch(size_t use, size_t dest) {
        if (use >= code.size() || dest > code.size() || ((use | dest) % 4))
            throw std::logic_error("invalid ARM64 branch position");
        uint32_t word;
        std::memcpy(&word, code.data() + use, 4);
        const bool direct = (word & 0xfc000000u) == 0x14000000;
        const auto distance = (int64_t(dest) - int64_t(use)) / 4;
        const auto limit = direct ? 1 << 25 : 1 << 18;
        if (distance < -limit || distance >= limit)
            throw std::runtime_error("ARM64 branch exceeds native displacement range");
        word |= (static_cast<uint32_t>(distance) & (2 * limit - 1)) << (direct ? 0 : 5);
        std::memcpy(code.data() + use, &word, 4);
    }
    void here(size_t use) {
        patch(use, code.size());
    }
    void ret() {
        insn(0xd65f03c0);
    }
    void unwind(const std::string& name, size_t begin) {
        // UNWIND_ARM64_MODE_FRAME. FP and LR are the only saved registers.
        image.reference(Area::procedures, name, Fixup::address64);
        auto& table = image[Area::procedures].bytes;
        obj::put32(table, obj::checked(code.size() - begin));
        obj::put32(table, 0x04000000);
        obj::put64(table, 0);
        obj::put64(table, 0);
    }
};
} // namespace hap::arm64

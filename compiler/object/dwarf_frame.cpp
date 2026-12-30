#include "object/image.hpp"

namespace hap::obj {
namespace {
void uleb(Bytes& bytes, unsigned value) {
    do {
        const auto digit = value & 127;
        value >>= 7;
        bytes.push_back(static_cast<uint8_t>(digit | (value ? 128 : 0)));
    } while (value);
}
void finish(Bytes& bytes, size_t start) {
    while (bytes.size() % 8)
        bytes.push_back(0); // DW_CFA_nop
    const auto length = checked(bytes.size() - start - 4);
    for (unsigned i = 0; i != 4; ++i)
        bytes.at(start + i) = static_cast<uint8_t>(length >> (8 * i));
}
void common_frame(Bytes& b) {
    put32(b, 0); // length
    put32(b, 0); // CIE identifier in .eh_frame
    b.insert(b.end(), {
                          1, 'z', 'R', 0, // augmentation data with an explicit pointer encoding
                          1, 0x78, 16,    // scale code by 1, data by -8, return in RIP
#ifdef __APPLE__
                          1, 0x10, // Darwin uses pointer-width PC-relative fields
#else
                          1, 0x1b, // DW_EH_PE_pcrel | DW_EH_PE_sdata4
#endif
                          0x0c, 7, 8, // DW_CFA_def_cfa rsp + 8
                          0x90, 1,    // DW_CFA_offset rip, -8
                      });
    finish(b, 0);
}
void advance_location(Bytes& bytes, unsigned distance) {
    if (distance <= 63)
        bytes.push_back(static_cast<uint8_t>(0x40 | distance));
    else {
        bytes.push_back(2); // DW_CFA_advance_loc1
        bytes.push_back(static_cast<uint8_t>(distance));
    }
}
} // namespace

// The runtime throws through generated calls. The unwinder needs the
// actual address of every saved register, even for large or SIMD frames.
void Image::unwind(const std::string& name, size_t length, uint8_t allocation_end, unsigned bytes,
                   std::span<const RegisterSave> saves) {
    auto& out = (*this)[Area::unwind].bytes;
    if (out.empty())
        common_frame(out);
    const auto start = out.size();
    put32(out, 0);
    put32(out, checked(start + 4)); // distance back to the single CIE
    // A code rel32 counts from the end of the field. Here it counts
    // from the field itself, so undo the four-byte instruction bias.
    reference(Area::unwind, name, Fixup::rel32, 4);
#ifdef __APPLE__
    put32(out, 0); // upper half of the 64-bit initial location
    put64(out, checked(length));
    // A small frameless call can encode its entire stack, including the
    // return address, in eight bits. Retain the FDE for the linker and
    // use it directly for register saves and large or probed frames.
    reference(Area::procedures, name, Fixup::address64);
    auto& compact = (*this)[Area::procedures].bytes;
    put32(compact, checked(length));
    constexpr uint32_t stack_immediate = 0x02000000, dwarf = 0x04000000;
    const auto words = bytes / 8 + 1;
    put32(compact, saves.empty() && words <= 255 ? stack_immediate | (words << 16) : dwarf);
    put64(compact, 0);
    put64(compact, 0);
#else
    put32(out, checked(length));
#endif
    out.push_back(0); // no per-function augmentation
    advance_location(out, allocation_end);
    out.push_back(0x0e); // DW_CFA_def_cfa_offset
    uleb(out, bytes + 8);
    auto end = static_cast<unsigned>(allocation_end);
    for (const auto& save : saves) {
        advance_location(out, save.end - end);
        end = save.end;
        // Encoding order is RAX RCX RDX RBX RSP RBP RSI RDI R8..R15.
        constexpr unsigned dwarf[]{0, 2, 1, 3, 7, 6, 4, 5, 8, 9, 10, 11, 12, 13, 14, 15};
        const auto reg = save.integer ? dwarf[save.reg] : 17 + save.reg;
        out.push_back(static_cast<uint8_t>(0x80 | reg));
        uleb(out, (bytes + 8 - save.offset) / 8);
    }
    finish(out, start);
}
} // namespace hap::obj

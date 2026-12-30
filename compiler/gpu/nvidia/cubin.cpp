#include "gpu/nvidia/target.hpp"
#include "gpu/elf.hpp"

namespace hap::gpu::nvidia {
namespace {
using namespace obj;
enum SectionId : uint32_t { none, names, strings, symbols, global, info, constants, code, sections };
constexpr uint32_t constant_symbol = 2, entry_symbol = 3;
constexpr uint32_t sm = 75, abi = 128;
using elf::Part;
using elf::append;
void symbol(Bytes& out, uint32_t name, uint16_t flags, SectionId owner, uint64_t size) {
    put32(out, name);
    put16(out, flags);
    put16(out, static_cast<uint16_t>(owner));
    put64(out, 0);
    put64(out, size);
}
void attribute(Bytes& out, uint16_t kind, std::initializer_list<uint32_t> words) {
    put16(out, kind);
    put16(out, static_cast<uint16_t>(words.size() * 4));
    for (auto v : words)
        put32(out, v);
}
void segment(Bytes& out, uint32_t kind, uint64_t offset, uint64_t length) {
    put32(out, kind);
    put32(out, 5);
    put64(out, offset);
    put64(out, 0);
    put64(out, 0);
    put64(out, length);
    put64(out, length);
    put64(out, 8);
}
} // namespace

// ELF64 CUDA executable, one leaf entry, no relocation, PTX, debug,
// external symbols, scratch stack or dynamically allocated shared memory.
obj::Bytes cubin(const Code& kernel) {
    const device::turing::Layout layout{kernel.arity};
    if (!layout.accepts(kernel.registers) || kernel.text.empty() || kernel.text.size() % 128 ||
        kernel.early_exit % 16 || kernel.exit % 16 || kernel.early_exit >= kernel.exit ||
        kernel.exit >= kernel.text.size())
        throw std::logic_error("invalid Turing entry");
    std::array<Part, sections> parts{};
    auto& names_table = parts[names].data;
    names_table.push_back(0);
    auto define = [&](SectionId id, std::string_view name, uint32_t type, uint32_t flags, uint32_t align,
                      uint32_t link = 0, uint32_t value = 0, uint32_t stride = 0) {
        auto& p = parts[id];
        p.name = append(names_table, name);
        p.type = type;
        p.flags = flags;
        p.align = align;
        p.link = link;
        p.info = value;
        p.stride = stride;
    };
    define(names, ".shstrtab", 3, 0, 1);
    define(strings, ".strtab", 3, 0, 1);
    define(symbols, ".symtab", 2, 0, 8, strings, entry_symbol, 24);
    define(global, ".nv.info", 0x70000000, 0, 4, symbols);
    define(info, ".nv.info.hap_map", 0x70000000, 0x40, 4, symbols, code);
    define(constants, ".nv.constant0.hap_map", 1, 0x42, 4, 0, code);
    define(code, ".text.hap_map", 1, 6, 128, symbols, (kernel.registers << 24) | entry_symbol);
    auto& string_table = parts[strings].data;
    string_table.push_back(0);
    auto& syms = parts[symbols].data;
    symbol(syms, 0, 0, none, 0);
    symbol(syms, append(string_table, ".text.hap_map"), 3, code, 0);
    symbol(syms, append(string_table, ".nv.constant0.hap_map"), 3, constants, 0);
    symbol(syms, append(string_table, "hap_map"), 0x1012, code, kernel.text.size());

    auto& metadata = parts[global].data;
    attribute(metadata, 0x1104, {entry_symbol, 0}); // frame size
    attribute(metadata, 0x2f04, {entry_symbol, kernel.registers});
    attribute(metadata, 0x1204, {entry_symbol, 0}); // stack size
    auto& entry = parts[info].data;
    attribute(entry, 0x1c04, {kernel.early_exit, kernel.exit});
    put32(entry, 0x00ff1b03);
    // Byte offsets in constant bank zero. A sequence of 64-bit
    // addresses is followed by the count and optional 32-bit strides.
    for (uint32_t i = 0; i < layout.arguments(); ++i)
        attribute(entry, 0x1704,
                  {0, i | (layout.offset(i) << 16), i < layout.pointers() ? 0x21f000u : 0x11f000u});
    const auto params = layout.offset(layout.arguments());
    put32(entry, (params << 16) | 0x1903);
    attribute(entry, 0x0a04, {constant_symbol, (params << 16) | 0x160});
    attribute(entry, 0x3704, {abi});
    attribute(entry, 0x3604, {1});
    parts[constants].data.resize(0x160 + params);
    parts[code].data = kernel.text;

    Bytes image(64);
    const auto shoff = elf::layout(image, parts);
    const auto phoff = checked(image.size());
    segment(image, 6, phoff, 3 * 56);
    segment(image, 1, parts[constants].offset, shoff - parts[constants].offset);
    segment(image, 1, phoff, 3 * 56);

    elf::header(image, {0x7f, 'E', 'L', 'F', 2, 1, 1, 0x33, 7}, 2, 190, abi, (sm << 16) | 0x500 | sm, shoff,
                sections, names, phoff, 3);
    return image;
}
} // namespace hap::gpu::nvidia

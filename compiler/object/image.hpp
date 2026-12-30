#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace hap::obj {
using Bytes = std::vector<uint8_t>;
inline uint32_t checked(size_t value) {
    if (value > UINT32_MAX)
        throw std::runtime_error("object exceeds a 32-bit format limit");
    return static_cast<uint32_t>(value);
}
inline void put16(Bytes& b, uint16_t x) {
    b.push_back(static_cast<uint8_t>(x));
    b.push_back(static_cast<uint8_t>(x >> 8));
}
inline void put32(Bytes& b, uint32_t x) {
    put16(b, static_cast<uint16_t>(x));
    put16(b, static_cast<uint16_t>(x >> 16));
}
inline void put64(Bytes& b, uint64_t x) {
    put32(b, static_cast<uint32_t>(x));
    put32(b, static_cast<uint32_t>(x >> 32));
}

enum class Area { text, data, procedures, unwind };
// A named call has a distinct Mach-O relocation from a PC-relative
// address. AArch64 address materialization uses a pair of instructions.
enum class Fixup { rel32, rva, address64, branch32, branch26, page21, pageoff12 };
struct Reference {
    uint32_t offset;
    uint32_t symbol;
    Fixup kind;
};
struct Section {
    Bytes bytes;
    std::vector<Reference> refs;
};
struct Symbol {
    std::string name;
    uint32_t offset;
    uint16_t number;
    bool external;
    bool function;
};

// Register number, end of the instruction in the prologue, and byte
// offset from the adjusted stack pointer for an x64 save.
struct RegisterSave {
    unsigned reg, end, offset;
    bool integer = false;
};

// A symbol index remains stable as forward declarations are resolved.
class Image {
    std::map<std::string, uint32_t, std::less<>> lookup;
    std::map<std::string, std::string, std::less<>> pool;
    std::map<std::pair<size_t, Bytes>, std::string> small_constants;
    uint32_t intern(const std::string& name);
    void unwind(const std::string&, size_t, uint8_t, unsigned, std::span<const RegisterSave>);

  public:
    std::array<Section, 4> sections;
    std::vector<Symbol> symbols;
    Section& operator[](Area area) {
        return sections[static_cast<size_t>(area)];
    }
    void define(const std::string& name, Area, bool visible = false, bool function = false);
    void reference(Area, const std::string&, Fixup, uint32_t addend = 0);
    std::string string(const std::string& value);
    std::string constant(const Bytes& data, size_t alignment);
    void frame(const std::string& symbol, size_t length, uint8_t allocation_end, unsigned bytes,
               std::span<const RegisterSave> saves = {});
};

Bytes coff(const Image& image);
Bytes elf(const Image& image);
Bytes macho(const Image& image);
} // namespace hap::obj

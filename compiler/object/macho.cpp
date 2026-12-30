#include "object/image.hpp"

#include <algorithm>
#include <cstring>

namespace hap::obj {
namespace {
#ifdef __aarch64__
constexpr bool arm64 = true;
#else
constexpr bool arm64 = false;
#endif

// Darwin MH_OBJECT, little-endian Mach-O 64. File offsets are 32-bit
// even when the corresponding section addresses have 64 bits.
uint32_t aligned(size_t value, uint32_t alignment) {
    return checked((value + alignment - 1) & ~size_t(alignment - 1));
}
void name16(Bytes& out, std::string_view name) {
    if (name.size() > 16)
        throw std::logic_error("oversize segment name");
    out.insert(out.end(), name.begin(), name.end());
    out.resize(out.size() + 16 - name.size());
}
template <class T> void patch(Bytes& out, uint32_t offset, T value) {
    if (offset > out.size() || out.size() - offset < sizeof(value))
        throw std::logic_error("invalid Mach-O fixup");
    std::memcpy(out.data() + offset, &value, sizeof(value));
}

struct Block {
    const char* segment;
    const char* name;
    uint32_t alignment, attributes;
    uint32_t number = 0, address = 0, relocations = 0;
    Bytes contents, records;
    void relocate(uint32_t offset, uint32_t index, unsigned type, bool relative, bool wide = false,
                  bool external = true) {
        if (index >= (1u << 24) || offset > INT32_MAX)
            throw std::runtime_error("Mach-O relocation exceeds the format limit");
        put32(records, offset);
        put32(records, index | (unsigned(relative) << 24) | ((wide ? 3u : 2u) << 25) |
                           (unsigned(external) << 27) | (type << 28));
    }
    void header(Bytes& result, uint32_t origin) const {
        name16(result, name);
        name16(result, segment);
        put64(result, address);
        put64(result, contents.size());
        put32(result, origin + address);
        put32(result, alignment);
        put32(result, records.empty() ? 0u : relocations);
        put32(result, checked(records.size() / 8));
        put32(result, attributes);
        result.resize(result.size() + 12);
    }
};
using Blocks = std::array<Block, 4>;

struct Names {
    Bytes table;
    Bytes strings{0};
    std::vector<uint32_t> indices;
    uint32_t local = 0, visible = 0, missing = 0;
    uint32_t data_base = 0;
    uint32_t add(std::string_view name, unsigned type, const Block* section, uint32_t offset) {
        const auto index = checked(table.size() / 16);
        if (name.empty() || name.find('\0') != name.npos)
            throw std::logic_error("invalid Mach-O symbol name");
        put32(table, checked(strings.size()));
        strings.push_back('_');
        strings.insert(strings.end(), name.begin(), name.end());
        strings.push_back(0);
        table.push_back(static_cast<uint8_t>(type));
        table.push_back(static_cast<uint8_t>(section ? section->number : 0));
        put16(table, 0);
        put64(table, section ? uint64_t(section->address) + offset : 0);
        return index;
    }
    Names(const Image& image, const Blocks& sections) : indices(image.symbols.size()) {
        // Relocations retain the image symbol index until this final
        // partition into local definitions, exports and imports.
        auto define = [&](const Symbol& symbol, unsigned type) {
            const Block* block = symbol.number ? &sections.at(symbol.number - 1) : nullptr;
            if (block && (!block->number || symbol.offset > block->contents.size()))
                throw std::logic_error("invalid Mach-O definition");
            indices.at(&symbol - image.symbols.data()) = add(symbol.name, type, block, symbol.offset);
        };
        if (sections[1].number) {
            data_base = add("$hapanta_const", 0x0e, &sections[1], 0);
            ++local;
        }
        for (const auto& symbol : image.symbols)
            if (symbol.number && !symbol.external) {
                define(symbol, 0x0e);
                ++local;
            }
        for (const auto& symbol : image.symbols)
            if (symbol.number && symbol.external) {
                define(symbol, 0x0f);
                ++visible;
            }
        for (const auto& symbol : image.symbols)
            if (!symbol.number) {
                if (!symbol.external)
                    throw std::logic_error("undefined local Mach-O symbol");
                define(symbol, 1);
                ++missing;
            }
        strings.resize(aligned(strings.size(), 8));
    }
    void commands(Bytes& out, uint32_t position) const {
        put32(out, 2); // LC_SYMTAB
        put32(out, 24);
        put32(out, position);
        put32(out, checked(table.size() / 16));
        put32(out, checked(position + table.size()));
        put32(out, checked(strings.size()));
        put32(out, 0x0b); // LC_DYSYMTAB
        put32(out, 80);
        put32(out, 0);
        put32(out, local);
        put32(out, local);
        put32(out, visible);
        put32(out, local + visible);
        put32(out, missing);
        out.resize(out.size() + 48);
    }
};

void fixups(const Image& image, const Names& names, Blocks& sections, Area area) {
    const auto index = static_cast<size_t>(area);
    auto& block = sections[index];
    const auto& refs = image.sections[index].refs;
    auto previous = block.contents.size();
    // Darwin consumes relocation pairs at equal offsets and all other
    // relocations in descending address order.
    for (auto it = refs.rbegin(); it != refs.rend(); ++it) {
        const auto& ref = *it;
        const auto& symbol = image.symbols.at(ref.symbol);
        const auto dest = names.indices.at(ref.symbol);
        const auto pos = ref.offset;
        const bool wide = ref.kind == Fixup::address64 || area == Area::unwind;
        if (pos > previous || previous - pos < (wide ? 8u : 4u))
            throw std::logic_error("invalid Mach-O relocation bounds");
        previous = pos;
        if (area == Area::unwind || area == Area::procedures) {
            if (symbol.number != 1 || !symbol.function)
                throw std::logic_error("missing Mach-O unwind destination");
            if (area == Area::unwind) {
                // Both sections already have their final object addresses.
                // ld reads PC-relative FDEs directly without a relocation.
                patch(block.contents, pos, uint64_t(symbol.offset) - block.address - pos);
            } else {
                patch(block.contents, pos, uint64_t(symbol.offset));
                block.relocate(pos, sections[0].number, 0, false, true, false);
            }
        } else if (area == Area::data && ref.kind == Fixup::rel32) {
            // A relative data pointer means symbol - (field + 4) + addend.
            uint32_t value;
            std::memcpy(&value, block.contents.data() + pos, sizeof(value));
            patch(block.contents, pos, value - pos - 4u);
            block.relocate(pos, names.data_base, arm64 ? 1 : 5, false); // SUBTRACTOR
            block.relocate(pos, dest, 0, false);                        // UNSIGNED
        } else if (area == Area::data && ref.kind == Fixup::address64)
            block.relocate(pos, dest, 0, false, true);
        else if (area == Area::text && !arm64 && (ref.kind == Fixup::rel32 || ref.kind == Fixup::branch32))
            block.relocate(pos, dest, ref.kind == Fixup::branch32 ? 2 : 1, true);
        else if (area == Area::text && arm64 && !(pos % 4) && ref.kind == Fixup::branch26)
            block.relocate(pos, dest, 2, true);
        else if (area == Area::text && arm64 && !(pos % 4) && ref.kind == Fixup::page21)
            block.relocate(pos, dest, 3, true);
        else if (area == Area::text && arm64 && !(pos % 4) && ref.kind == Fixup::pageoff12)
            block.relocate(pos, dest, 4, false);
        else
            throw std::logic_error("unsupported Mach-O reference");
    }
}
} // namespace

Bytes macho(const Image& image) {
    Blocks sections{{
        {"__TEXT", "__text", 5, 0x80000400},
        {"__DATA", "__const", 6, 0},
        {"__LD", "__compact_unwind", 3, 0x02000000},
        {"__TEXT", "__eh_frame", 3, 0x6800000b},
    }};
    uint32_t count = 0, size = 0;
    for (size_t i = 0; i != sections.size(); ++i) {
        auto& next = sections[i];
        if (i && image.sections[i].bytes.empty())
            continue;
        next.number = ++count;
        next.address = aligned(size, 1u << next.alignment);
        next.contents = image.sections[i].bytes;
        size = checked(next.address + next.contents.size());
    }
    const Names names(image, sections);
    const auto segment_size = 72u + count * 80;
    const auto commands = segment_size + 24 + 24 + 80;
    const auto origin = aligned(32 + commands, 64);
    auto cursor = aligned(size_t(origin) + size, 8);
    for (size_t i = 0; i != sections.size(); ++i) {
        auto& next = sections[i];
        fixups(image, names, sections, static_cast<Area>(i));
        next.relocations = cursor;
        cursor = checked(cursor + next.records.size());
    }

    Bytes out;
    out.reserve(checked(cursor + names.table.size() + names.strings.size()));
    put32(out, 0xfeedfacf);
    put32(out, arm64 ? 0x0100000c : 0x01000007);
    put32(out, arm64 ? 0 : 3);
    put32(out, 1); // MH_OBJECT
    put32(out, 4);
    put32(out, commands);
    put64(out, 0);
    put32(out, 0x19); // LC_SEGMENT_64
    put32(out, segment_size);
    name16(out, "");
    put64(out, 0);
    put64(out, size);
    put64(out, origin);
    put64(out, size);
    put32(out, 7);
    put32(out, 7);
    put32(out, count);
    put32(out, 0);
    for (const auto& block : sections)
        if (block.number)
            block.header(out, origin);
    put32(out, 0x32); // LC_BUILD_VERSION
    put32(out, 24);
    put32(out, 1); // PLATFORM_MACOS
    put32(out, 15u << 16);
    put64(out, 0);
    names.commands(out, cursor);
    if (out.size() != 32 + commands)
        throw std::logic_error("invalid Mach-O command layout");
    for (const auto& block : sections)
        if (block.number) {
            out.resize(origin + block.address);
            out.insert(out.end(), block.contents.begin(), block.contents.end());
        }
    out.resize(aligned(out.size(), 8));
    for (const auto& block : sections)
        out.insert(out.end(), block.records.begin(), block.records.end());
    out.insert(out.end(), names.table.begin(), names.table.end());
    out.insert(out.end(), names.strings.begin(), names.strings.end());
    return out;
}
} // namespace hap::obj

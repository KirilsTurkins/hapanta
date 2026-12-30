#include "object/image.hpp"

#include <elf.h>
#include <bit>
#include <cstring>
#include <type_traits>

namespace hap::obj {
namespace {
static_assert(std::endian::native == std::endian::little && sizeof(void*) == 8);
enum Index : uint16_t {
    null_section,
    text,
    data,
    unwind,
    text_reloc,
    data_reloc,
    unwind_reloc,
    symbols,
    strings,
    section_names,
    stack,
    section_count
};

template <class T> void append(Bytes& out, const T& entry) {
    static_assert(std::is_trivially_copyable_v<T>);
    auto start = out.size();
    out.resize(start + sizeof(entry));
    std::memcpy(out.data() + start, &entry, sizeof(entry));
}
uint32_t add_string(Bytes& table, std::string_view name) {
    const auto offset = checked(table.size());
    table.insert(table.end(), name.begin(), name.end());
    table.push_back(0);
    return offset;
}

class Object {
    std::array<Elf64_Shdr, section_count> headers{};
    std::array<Bytes, section_count> payloads;
    std::vector<uint32_t> indices;

    void section(Index index, std::string_view name, uint32_t type, uint64_t flags = 0,
                 size_t alignment = 1) {
        auto& sh = headers.at(index);
        sh.sh_name = add_string(payloads[section_names], name);
        sh.sh_type = type;
        sh.sh_flags = flags;
        sh.sh_addralign = alignment;
    }

    void symbol_table(const Image& image) {
        section(strings, ".strtab", SHT_STRTAB);
        payloads[strings].push_back(0);
        section(symbols, ".symtab", SHT_SYMTAB, 0, 8);
        auto& symtab = headers[symbols];
        symtab.sh_link = strings;
        symtab.sh_entsize = sizeof(Elf64_Sym);
        auto& table = payloads[symbols];
        append(table, Elf64_Sym{}); // symbol zero is reserved
        indices.resize(image.symbols.size());
        for (bool global : {false, true}) {
            if (global)
                symtab.sh_info = checked(table.size() / sizeof(Elf64_Sym));
            for (size_t i = 0; i != image.symbols.size(); ++i) {
                const auto& sym = image.symbols[i];
                if (sym.external != global)
                    continue;
                if (sym.name.empty() || sym.name.find('\0') != std::string::npos ||
                    (!sym.number && (!global || sym.name.starts_with('$') || sym.offset)) ||
                    (sym.number && (sym.number > data || sym.offset > payloads[sym.number].size())))
                    throw std::logic_error("invalid or unresolved object symbol " + sym.name);
                indices[i] = checked(table.size() / sizeof(Elf64_Sym));
                Elf64_Sym entry{};
                entry.st_name = add_string(payloads[strings], sym.name);
                entry.st_info =
                    ELF64_ST_INFO(global ? STB_GLOBAL : STB_LOCAL, sym.function ? STT_FUNC : STT_NOTYPE);
                entry.st_shndx = sym.number;
                entry.st_value = sym.offset;
                append(table, entry);
            }
        }
    }

    void relocations(const Section& source, Index target, Index reloc, std::string_view name) {
        section(reloc, name, SHT_RELA, SHF_INFO_LINK, 8);
        auto& header = headers[reloc];
        header.sh_entsize = sizeof(Elf64_Rela);
        header.sh_link = symbols;
        header.sh_info = target;
        auto& bytes = payloads[target];
        for (const auto& fix : source.refs) {
            const bool absolute = fix.kind == Fixup::address64;
            const size_t width = absolute ? 8 : 4;
            if (fix.kind == Fixup::rva || (absolute && target != data) ||
                size_t(fix.offset) + width > bytes.size() || fix.symbol >= indices.size())
                throw std::logic_error("invalid ELF reference");
            // ELF64 RELA carries the addend in the relocation. A rel32
            // instruction measures the distance from the *next* byte.
            int64_t addend{};
            std::memcpy(&addend, bytes.data() + fix.offset, width);
            std::memset(bytes.data() + fix.offset, 0, width);
            Elf64_Rela entry{};
            entry.r_offset = fix.offset;
            entry.r_info = ELF64_R_INFO(indices[fix.symbol], absolute ? R_X86_64_64 : R_X86_64_PC32);
            entry.r_addend = absolute ? addend : static_cast<int64_t>(static_cast<int32_t>(addend)) - 4;
            append(payloads[reloc], entry);
        }
    }

  public:
    explicit Object(const Image& image) {
        payloads[section_names].push_back(0);
        section(section_names, ".shstrtab", SHT_STRTAB);
        section(stack, ".note.GNU-stack", SHT_PROGBITS);
        section(text, ".text", SHT_PROGBITS, SHF_ALLOC | SHF_EXECINSTR, 64);
        const auto& code = image.sections[static_cast<size_t>(Area::text)];
        const auto& constants = image.sections[static_cast<size_t>(Area::data)];
        const auto& frames = image.sections[static_cast<size_t>(Area::unwind)];
        const auto& procedures = image.sections[static_cast<size_t>(Area::procedures)];
        if (!procedures.bytes.empty() || !procedures.refs.empty())
            throw std::logic_error("unexpected procedure table in ELF object");
        // Literal tables containing pointers are read-only after dynamic
        // relocation. Keep the executable mapping free of absolute fixups.
        const bool pointers = !constants.refs.empty();
        section(data, pointers ? ".data.rel.ro" : ".rodata", SHT_PROGBITS,
                SHF_ALLOC | (pointers ? SHF_WRITE : 0), 64);
        section(unwind, ".eh_frame", SHT_PROGBITS, SHF_ALLOC, 8);
        payloads[text] = code.bytes;
        payloads[data] = constants.bytes;
        payloads[unwind] = frames.bytes;
        symbol_table(image);
        relocations(code, text, text_reloc, ".rela.text");
        relocations(constants, data, data_reloc, pointers ? ".rela.data.rel.ro" : ".rela.rodata");
        relocations(frames, unwind, unwind_reloc, ".rela.eh_frame");
    }

    Bytes serialize() {
        Elf64_Ehdr header{};
        std::memcpy(header.e_ident, ELFMAG, SELFMAG);
        header.e_ident[EI_CLASS] = ELFCLASS64;
        header.e_ident[EI_DATA] = ELFDATA2LSB;
        header.e_ident[EI_VERSION] = EV_CURRENT;
        header.e_type = ET_REL;
        header.e_machine = EM_X86_64;
        header.e_version = EV_CURRENT;
        header.e_ehsize = sizeof(header);
        header.e_shentsize = sizeof(Elf64_Shdr);
        header.e_shnum = section_count;
        header.e_shstrndx = section_names;
        Bytes result(sizeof(header));
        for (size_t i = 1; i < section_count; ++i) {
            auto& sh = headers[i];
            while (result.size() % sh.sh_addralign)
                result.push_back(0);
            sh.sh_offset = result.size();
            sh.sh_size = payloads[i].size();
            result.insert(result.end(), payloads[i].begin(), payloads[i].end());
        }
        while (result.size() % 8)
            result.push_back(0);
        header.e_shoff = result.size();
        for (const auto& sh : headers)
            append(result, sh);
        std::memcpy(result.data(), &header, sizeof(header));
        return result;
    }
};
} // namespace

Bytes elf(const Image& image) {
    return Object(image).serialize();
}
} // namespace hap::obj

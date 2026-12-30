#include "link/pe.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <limits>

namespace hap::linker::detail {
using namespace artifact;
namespace {
constexpr uint32_t readonly = IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ;
constexpr size_t header_at = 128;

uint32_t end(const Section& s) {
    return aligned(size_t(s.rva) + s.extent, page);
}
void require(bool ok, const char* message) {
    if (!ok)
        throw std::invalid_argument(message);
}
template <class T> void add(Bytes& out, const T& value) {
    const auto* begin = reinterpret_cast<const uint8_t*>(&value);
    out.insert(out.end(), begin, begin + sizeof(value));
}
void append_table(Platform& p, size_t index, std::string name, Bytes data, uint32_t flags = readonly) {
    const auto size = narrow(data.size());
    const auto address = append(p, std::move(name), flags, std::move(data));
    p.directories.at(index) = {address, size};
}
} // namespace

uint32_t append(Platform& p, std::string name, uint32_t flags, Bytes data) {
    if (data.empty())
        return 0;
    const auto address = end(p.sections.back());
    if (uint64_t(address) + data.size() > maximum)
        throw std::invalid_argument("local image exceeds 256 MiB");
    p.sections.push_back({std::move(name), address, narrow(data.size()), flags, std::move(data)});
    return address;
}

// All application code is above all runtime code. Both tables use
// image-relative function addresses. Windows unwinding requires one
// contiguous table sorted by PC, including for C++ faults through HIR.
void unwind(Platform& p, Bytes procedures) {
    if (procedures.empty())
        return;
    const auto d = p.directories[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    auto& section = p.section(d.rva, d.size);
    require(d.rva == section.rva && d.size == section.data.size() && section.name == ".pdata",
            "unexpected platform unwind layout");
    require(d.size % 12 == 0 && procedures.size() % 12 == 0, "invalid x64 procedure record");
    struct Record {
        uint32_t begin, end, info;
    };
    static_assert(sizeof(Record) == 12);
    std::vector<Record> methods(procedures.size() / sizeof(Record));
    std::memcpy(methods.data(), procedures.data(), procedures.size());
    std::ranges::sort(methods, {}, &Record::begin);
    Bytes table(section.data);
    uint32_t last = 0;
    if (table.size() >= sizeof(Record))
        std::memcpy(&last, table.data() + table.size() - 8, 4);
    for (const auto& entry : methods) {
        require(entry.begin >= last && entry.begin < entry.end &&
                    p.section(entry.begin, entry.end - entry.begin).name == ".htext" &&
                    p.section(entry.info, 4).name == ".xdata",
                "overlapping or invalid application unwind");
        add(table, entry);
        last = entry.end;
    }
    if (table.size() <= aligned(section.extent, page)) {
        section.extent = narrow(table.size());
        section.data = std::move(table);
        p.directories[IMAGE_DIRECTORY_ENTRY_EXCEPTION].size = section.extent;
    } else {
        // Preserve the platform's address space, including any direct
        // references to its original records. The OS uses the joined table.
        section.name = ".rtfunc";
        append_table(p, IMAGE_DIRECTORY_ENTRY_EXCEPTION, ".pdata", std::move(table));
    }
}

void rebase(Platform& p) {
    auto& addresses = p.relocations;
    std::ranges::sort(addresses);
    require(!addresses.empty() && std::adjacent_find(addresses.begin(), addresses.end()) == addresses.end(),
            "invalid image relocations");
    Bytes table;
    for (size_t i = 0; i < addresses.size();) {
        const auto block = addresses[i] & ~(page - 1);
        auto j = i + 1;
        while (j < addresses.size() && addresses[j] - block < page)
            ++j;
        const auto size = aligned(8 + 2 * (j - i), 4);
        const auto start = table.size();
        add(table, block);
        add(table, size);
        for (; i < j; ++i) {
            (void)p.section(addresses[i], 8);
            const auto fixup = static_cast<uint16_t>((IMAGE_REL_BASED_DIR64 << 12) | (addresses[i] - block));
            add(table, fixup);
        }
        table.resize(start + size, 0); // ABSOLUTE padding entry
    }
    append_table(p, IMAGE_DIRECTORY_ENTRY_BASERELOC, ".reloc", std::move(table),
                 readonly | IMAGE_SCN_MEM_DISCARDABLE);
}

Bytes executable(const Platform& p, uint32_t contract_rva, uint32_t& contract_offset) {
    require(!p.sections.empty() && p.sections.size() <= 32, "invalid image section count");
    IMAGE_DOS_HEADER dos{};
    dos.e_magic = IMAGE_DOS_SIGNATURE;
    dos.e_lfanew = header_at;
    IMAGE_NT_HEADERS64 pe{};
    pe.Signature = IMAGE_NT_SIGNATURE;
    auto& file = pe.FileHeader;
    file.Machine = IMAGE_FILE_MACHINE_AMD64;
    file.NumberOfSections = static_cast<WORD>(p.sections.size());
    file.SizeOfOptionalHeader = sizeof(pe.OptionalHeader);
    file.Characteristics = IMAGE_FILE_EXECUTABLE_IMAGE | IMAGE_FILE_LARGE_ADDRESS_AWARE;
    auto& opt = pe.OptionalHeader;
    opt.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC;
    opt.MajorLinkerVersion = 1;
    opt.AddressOfEntryPoint = p.startup;
    opt.ImageBase = base;
    opt.SectionAlignment = page;
    opt.FileAlignment = disk;
    opt.MajorOperatingSystemVersion = 6;
    opt.MajorSubsystemVersion = 6;
    opt.Subsystem = IMAGE_SUBSYSTEM_WINDOWS_CUI;
    opt.DllCharacteristics = IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA |
                             IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE | IMAGE_DLLCHARACTERISTICS_NX_COMPAT |
                             IMAGE_DLLCHARACTERISTICS_TERMINAL_SERVER_AWARE;
    opt.SizeOfStackReserve = 8 * 1024 * 1024;
    opt.SizeOfStackCommit = page;
    opt.SizeOfHeapReserve = 1024 * 1024;
    opt.SizeOfHeapCommit = page;
    opt.SizeOfHeaders =
        aligned(header_at + sizeof(pe) + p.sections.size() * sizeof(IMAGE_SECTION_HEADER), disk);
    opt.SizeOfImage = end(p.sections.back());
    opt.NumberOfRvaAndSizes = IMAGE_NUMBEROF_DIRECTORY_ENTRIES;
    require(opt.SizeOfHeaders <= page && (p.section(p.startup, 1).flags & IMAGE_SCN_MEM_EXECUTE),
            "invalid image entry");
    for (size_t i = 0; i < p.directories.size(); ++i) {
        const auto& d = p.directories[i];
        if (d.size)
            (void)p.section(d.rva, d.size);
        opt.DataDirectory[i] = {d.rva, d.size};
    }
    std::vector<IMAGE_SECTION_HEADER> headers;
    uint32_t cursor = opt.SizeOfHeaders;
    uint32_t address = page;
    for (const auto& s : p.sections) {
        IMAGE_SECTION_HEADER h{};
        require(s.name.size() <= sizeof(h.Name) && address == s.rva && s.data.size() <= s.extent,
                "invalid native section");
        require((s.flags & (IMAGE_SCN_MEM_WRITE | IMAGE_SCN_MEM_EXECUTE)) !=
                    (IMAGE_SCN_MEM_WRITE | IMAGE_SCN_MEM_EXECUTE),
                "writable machine code");
        std::memcpy(h.Name, s.name.data(), s.name.size());
        h.Misc.VirtualSize = s.extent;
        h.VirtualAddress = s.rva;
        h.PointerToRawData = s.data.empty() ? 0 : cursor;
        h.SizeOfRawData = aligned(s.data.size(), disk);
        h.Characteristics = s.flags;
        if (s.name == ".hdata" && contract_rva >= s.rva) {
            const auto displacement = contract_rva - s.rva;
            require(size_t(displacement) + 20 <= s.data.size(), "invalid deployment descriptor");
            contract_offset = narrow(size_t(cursor) + displacement);
        }
        if (s.flags & IMAGE_SCN_CNT_CODE) {
            if (!opt.BaseOfCode)
                opt.BaseOfCode = address;
            opt.SizeOfCode += h.SizeOfRawData;
        }
        if (s.flags & IMAGE_SCN_CNT_INITIALIZED_DATA)
            opt.SizeOfInitializedData += h.SizeOfRawData;
        if (s.flags & IMAGE_SCN_CNT_UNINITIALIZED_DATA)
            opt.SizeOfUninitializedData += s.extent;
        address = end(s);
        cursor = narrow(size_t(cursor) + h.SizeOfRawData);
        headers.push_back(h);
    }
    require(contract_offset != 0, "missing native deployment descriptor");
    require(cursor <= maximum, "executable too large");
    Bytes out;
    out.reserve(cursor);
    add(out, dos);
    out.resize(header_at, 0);
    add(out, pe);
    for (const auto& h : headers)
        add(out, h);
    out.resize(opt.SizeOfHeaders, 0);
    for (const auto& s : p.sections) {
        out.insert(out.end(), s.data.begin(), s.data.end());
        out.resize(aligned(out.size(), disk), 0);
    }
    require(out.size() == cursor, "file layout mismatch");
    return out;
}
} // namespace hap::linker::detail

// Toolchain build utility. Consumes the /NOENTRY platform link just
// produced from Hapanta's runtime and the system libraries. There is no
// PE loader, archive parser or Microsoft linker in the finalizer.
#include "link/platform.hpp"
#include "link/profiles.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <iostream>

namespace hap::linker {
namespace {
using namespace artifact;
void require(bool ok, std::string_view what) {
    if (!ok)
        throw std::invalid_argument("unsupported runtime contribution: " + std::string(what));
}

template <class T> T item(View bytes, size_t offset) {
    require(offset <= bytes.size() && sizeof(T) <= bytes.size() - offset, "range");
    T out{};
    std::memcpy(&out, bytes.data() + offset, sizeof(out));
    return out;
}

void roots(Platform& p, View index) {
    const auto magic = view("HapantaRuntime01");
    Reader names(index);
    const auto count = names.count(65536, 4);
    for (auto& s : p.sections) {
        if (s.name != ".rdata")
            continue;
        const auto marker = std::ranges::search(s.data, magic);
        require(!marker.empty(), "missing linker roots");
        const auto offset = static_cast<size_t>(marker.begin() - s.data.begin());
        Reader table(View(s.data).subspan(offset + magic.size()));
        require(table.u32() == count, "runtime index length");
        p.startup = table.u32();
        p.entry_branch = table.u32();
        p.requirements_branch = table.u32();
        for (uint32_t i = 0; i < count; ++i) {
            const auto key = names.text();
            const auto rva = table.u32();
            require(p.symbols.emplace(key, rva).second, "duplicate root");
        }
        names.finish();
        // This build-time address table is not needed at runtime.
        std::fill(marker.begin(), s.data.end() - static_cast<ptrdiff_t>(table.remaining()), uint8_t{});
        return;
    }
    require(false, "missing runtime data");
}

void imports(Platform& p) {
    const auto d = p.directories[IMAGE_DIRECTORY_ENTRY_IMPORT];
    const auto bytes = p.bytes(d.rva, d.size);
    for (size_t offset = 0; offset < bytes.size(); offset += sizeof(IMAGE_IMPORT_DESCRIPTOR)) {
        const auto dep = item<IMAGE_IMPORT_DESCRIPTOR>(bytes, offset);
        if (!dep.Name)
            return;
        std::string name;
        for (uint32_t i = 0; i <= 256; ++i) {
            const auto c = p.bytes(dep.Name + i, 1).front();
            if (!c)
                break;
            name += static_cast<char>(c);
        }
        require(!name.empty() && name.size() <= 256, "invalid OS import");
        p.imports.push_back(std::move(name));
    }
    require(false, "unterminated imports");
}

void relocations(Platform& p) {
    auto& d = p.directories[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    auto raw = p.bytes(d.rva, d.size);
    while (!raw.empty()) {
        const auto block = item<IMAGE_BASE_RELOCATION>(raw, 0);
        require(block.SizeOfBlock >= 8 && block.SizeOfBlock <= raw.size() && block.SizeOfBlock % 4 == 0,
                "invalid base relocations");
        for (uint32_t i = 8; i < block.SizeOfBlock; i += 2) {
            const auto value = item<uint16_t>(raw, i);
            const auto type = value >> 12;
            if (type == IMAGE_REL_BASED_ABSOLUTE)
                continue;
            require(type == IMAGE_REL_BASED_DIR64, "unknown relocation type");
            p.relocations.push_back(block.VirtualAddress + (value & 0x0fff));
        }
        raw = raw.subspan(block.SizeOfBlock);
    }
    require(p.sections.back().name == ".reloc" && p.sections.back().rva == d.rva, "relocation layout");
    p.sections.pop_back();
    d = {};
}

Platform platform(View contribution, View names, std::string profile) {
    const auto dos = item<IMAGE_DOS_HEADER>(contribution, 0);
    require(dos.e_magic == IMAGE_DOS_SIGNATURE && dos.e_lfanew > 0, "DOS header");
    const auto offset = static_cast<size_t>(dos.e_lfanew);
    const auto pe = item<IMAGE_NT_HEADERS64>(contribution, offset);
    const auto& file = pe.FileHeader;
    const auto& opt = pe.OptionalHeader;
    require(pe.Signature == IMAGE_NT_SIGNATURE && file.Machine == IMAGE_FILE_MACHINE_AMD64 &&
                (file.Characteristics & IMAGE_FILE_DLL) && opt.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
                file.SizeOfOptionalHeader == sizeof(opt) && opt.AddressOfEntryPoint == 0 &&
                opt.ImageBase == base && opt.SectionAlignment == page && opt.FileAlignment == disk &&
                opt.NumberOfRvaAndSizes == IMAGE_NUMBEROF_DIRECTORY_ENTRIES,
            "expected the x64 NOENTRY platform link");
    Platform p;
    p.profile = std::move(profile);
    for (size_t i = 0; i < p.directories.size(); ++i) {
        const auto& d = opt.DataDirectory[i];
        if (!d.Size)
            continue;
        switch (i) {
        case IMAGE_DIRECTORY_ENTRY_IMPORT:
        case IMAGE_DIRECTORY_ENTRY_IAT:
        case IMAGE_DIRECTORY_ENTRY_RESOURCE:
        case IMAGE_DIRECTORY_ENTRY_EXCEPTION:
        case IMAGE_DIRECTORY_ENTRY_BASERELOC:
        case IMAGE_DIRECTORY_ENTRY_TLS:
        case IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG:
            p.directories[i] = {d.VirtualAddress, d.Size};
            break;
        case IMAGE_DIRECTORY_ENTRY_DEBUG:
            break;
        default:
            require(false, "unknown platform directory " + std::to_string(i));
        }
    }
    for (uint16_t i = 0; i < file.NumberOfSections; ++i) {
        const auto h =
            item<IMAGE_SECTION_HEADER>(contribution, offset + sizeof(pe) + sizeof(IMAGE_SECTION_HEADER) * i);
        const auto count = std::min(h.Misc.VirtualSize, h.SizeOfRawData);
        require(uint64_t(h.PointerToRawData) + count <= contribution.size(), "section size");
        auto& s = p.sections.emplace_back();
        for (auto c : h.Name) {
            if (!c)
                break;
            s.name += static_cast<char>(c);
        }
        s.rva = h.VirtualAddress;
        s.extent = h.Misc.VirtualSize;
        s.flags = h.Characteristics;
        const auto bytes = contribution.subspan(h.PointerToRawData, count);
        s.data.assign(bytes.begin(), bytes.end());
    }
    const auto debug = opt.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
    if (debug.Size) {
        // A COFF group debug record contains a link timestamp and raw
        // file positions. Neither is meaningful after section layout.
        auto& s = p.section(debug.VirtualAddress, debug.Size);
        std::fill_n(s.data.begin() + (debug.VirtualAddress - s.rva), debug.Size, uint8_t{});
    }
    roots(p, names);
    imports(p);
    relocations(p);
    return p;
}

void collect(const std::filesystem::path& input, const std::filesystem::path& names,
             const std::filesystem::path& output, std::string profile) {
    const auto parts = platform(read(input), read(names), std::move(profile));
    const auto bytes = encode(parts);
    const auto check = decode_verified(bytes);
    publish(output, bytes);
    std::cout << check.profile << "  " << bytes.size() << " bytes  " << check.symbols.size() << " roots  "
              << check.relocations.size() << " absolute references  " << check.imports.size()
              << " OS imports\n";
}
} // namespace
} // namespace hap::linker

int wmain(int argc, wchar_t** argv) try {
    if (argc != 3)
        throw std::invalid_argument("expected PLATFORM_DIRECTORY OUTPUT_DIRECTORY");
    const std::filesystem::path input(argv[1]), output(argv[2]);
    for (const auto& profile : hap::linker::profile::profiles) {
        const std::string stem(profile.name);
        hap::linker::collect(input / (stem + ".platform"), input / (stem + ".names"),
                             output / ("hapanta-" + stem + ".hps"), stem);
    }
} catch (const std::exception& e) {
    std::cerr << "support collection: " << e.what() << '\n';
    return 1;
}

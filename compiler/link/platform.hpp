#pragma once

#include "artifact/bytes.hpp"

#include <map>

namespace hap::linker {
using artifact::Bytes;
using artifact::View;
inline constexpr uint64_t base = 0x140000000;
inline constexpr uint32_t page = 4096;
inline constexpr uint32_t disk = 512;
inline constexpr uint32_t revision = 1;

struct Directory {
    uint32_t rva{}, size{};
};
struct Section {
    std::string name;
    uint32_t rva{}, extent{}, flags{};
    Bytes data;
    bool contains(uint32_t address, size_t width) const {
        return address >= rva && uint64_t(address - rva) + width <= data.size();
    }
};

// Fixed platform sections share an RVA origin. All addresses are
// relative to the future image. No application, PE header, executable
// entry point or developer receipt is included in this archive.
struct Platform {
    std::string profile;
    uint32_t startup{}, entry_branch{}, requirements_branch{};
    std::array<Directory, 16> directories{};
    std::vector<Section> sections;
    std::vector<uint32_t> relocations;
    std::map<std::string, uint32_t, std::less<>> symbols;
    std::vector<std::string> imports;
    const Section& section(uint32_t rva, size_t width) const;
    Section& section(uint32_t rva, size_t width);
    View bytes(uint32_t rva, size_t width) const;
};

uint32_t aligned(size_t value, uint32_t alignment);
Bytes encode(const Platform&);
Platform decode_verified(View);
} // namespace hap::linker

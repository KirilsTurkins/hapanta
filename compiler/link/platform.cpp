#include "link/platform.hpp"
#include "link/profiles.hpp"

#include <utility>

namespace hap::linker {
using namespace artifact;
namespace {
constexpr std::string_view signature = "HapantaSupport";
void check(bool valid) {
    if (!valid)
        throw std::invalid_argument("invalid native support archive");
}
} // namespace

uint32_t aligned(size_t size, uint32_t alignment) {
    if (!alignment || (alignment & (alignment - 1)) || size > UINT32_MAX - alignment + 1)
        throw std::invalid_argument("native section alignment overflow");
    return (narrow(size) + alignment - 1) & ~(alignment - 1);
}

const Section& Platform::section(uint32_t rva, size_t width) const {
    for (const auto& s : sections)
        if (s.contains(rva, width))
            return s;
    throw std::invalid_argument("address outside native support");
}
Section& Platform::section(uint32_t rva, size_t width) {
    return const_cast<Section&>(std::as_const(*this).section(rva, width));
}
View Platform::bytes(uint32_t rva, size_t width) const {
    const auto& s = section(rva, width);
    return View(s.data).subspan(rva - s.rva, width);
}

Bytes encode(const Platform& p) {
    Writer w;
    w.raw(view(signature));
    w.u32(revision);
    w.text(p.profile);
    w.u32(p.startup);
    w.u32(p.entry_branch);
    w.u32(p.requirements_branch);
    for (const auto& d : p.directories) {
        w.u32(d.rva);
        w.u32(d.size);
    }
    w.u32(narrow(p.sections.size()));
    for (const auto& s : p.sections) {
        w.text(s.name);
        w.u32(s.rva);
        w.u32(s.extent);
        w.u32(s.flags);
        w.blob(s.data);
    }
    w.u32(narrow(p.relocations.size()));
    for (auto rva : p.relocations)
        w.u32(rva);
    w.u32(narrow(p.symbols.size()));
    for (const auto& [key, rva] : p.symbols) {
        w.text(key);
        w.u32(rva);
    }
    w.u32(narrow(p.imports.size()));
    for (const auto& name : p.imports)
        w.text(name);
    return w.take();
}

Platform decode_verified(View data) {
    Reader in(data);
    check(std::ranges::equal(in.raw(signature.size()), view(signature)) && in.u32() == revision);
    Platform p;
    p.profile = in.text(32);
    (void)profile::descriptor(p.profile);
    p.startup = in.u32();
    p.entry_branch = in.u32();
    p.requirements_branch = in.u32();
    for (auto& d : p.directories)
        d = {in.u32(), in.u32()};
    const auto sections = in.count(24, 20);
    uint32_t cursor = page;
    for (uint32_t i = 0; i < sections; ++i) {
        auto& s = p.sections.emplace_back();
        s.name = in.text(8);
        s.rva = in.u32();
        s.extent = in.u32();
        s.flags = in.u32();
        const auto bytes = in.blob(64 * 1024 * 1024);
        check(!s.name.empty() && s.rva == cursor && s.extent && bytes.size() <= s.extent &&
              (s.flags & 0xa0000000u) != 0xa0000000u);
        s.data.assign(bytes.begin(), bytes.end());
        cursor = aligned(size_t(cursor) + s.extent, page);
    }
    const auto relocs = in.count(1048576, 4);
    for (uint32_t i = 0; i < relocs; ++i) {
        const auto rva = in.u32();
        (void)p.section(rva, 8);
        p.relocations.push_back(rva);
    }
    const auto symbols = in.count(65536, 8);
    for (uint32_t i = 0; i < symbols; ++i) {
        const auto id = in.text();
        const auto rva = in.u32();
        (void)p.section(rva, 1);
        check(p.symbols.emplace(id, rva).second);
    }
    const auto imports = in.count(256, 4);
    for (uint32_t i = 0; i < imports; ++i) {
        auto name = in.text(256);
        check(!name.empty() &&
              name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.") ==
                  name.npos);
        p.imports.push_back(std::move(name));
    }
    in.finish();
    (void)p.section(p.startup, 1);
    check(p.bytes(p.entry_branch, 5)[0] == 0xe9 && p.bytes(p.requirements_branch, 5)[0] == 0xe9);
    for (const auto& d : p.directories)
        if (d.size)
            (void)p.section(d.rva, d.size);
    return p;
}
} // namespace hap::linker

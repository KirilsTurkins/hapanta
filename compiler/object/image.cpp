#include "object/image.hpp"

namespace hap::obj {
uint32_t Image::intern(const std::string& name) {
    auto [it, fresh] = lookup.try_emplace(name, checked(symbols.size()));
    if (fresh)
        symbols.push_back({name, 0, 0, true, false});
    return it->second;
}
void Image::define(const std::string& name, Area area, bool visible, bool function) {
    auto& sym = symbols[intern(name)];
    if (sym.number)
        throw std::runtime_error("duplicate symbol " + name);
    sym.offset = checked((*this)[area].bytes.size());
    sym.number = static_cast<uint16_t>(static_cast<unsigned>(area) + 1);
    sym.external = visible;
    sym.function = function;
}
void Image::reference(Area area, const std::string& name, Fixup kind, uint32_t addend) {
    auto& s = (*this)[area];
    s.refs.push_back({checked(s.bytes.size()), intern(name), kind});
    if (kind == Fixup::address64)
        put64(s.bytes, addend);
    else
        put32(s.bytes, addend);
}
std::string Image::string(const std::string& value) {
    auto [it, fresh] = pool.try_emplace(value);
    if (fresh) {
        Bytes bytes(value.begin(), value.end());
        bytes.push_back(0);
        it->second = constant(bytes, 1);
    }
    return it->second;
}
std::string Image::constant(const Bytes& data, size_t alignment) {
    auto& dst = (*this)[Area::data].bytes;
    if (!alignment || alignment > 64 || (alignment & (alignment - 1)))
        throw std::logic_error("bad constant alignment");
    // Pool masks and splats across kernels. Large user arrays already
    // have an SSA identity and would otherwise double the working set.
    std::string* pooled = nullptr;
    if (alignment > 1 && data.size() <= 64 && !data.empty()) {
        auto [it, fresh] = small_constants.try_emplace(std::make_pair(alignment, data));
        if (!fresh)
            return it->second;
        pooled = &it->second;
    }
    while (dst.size() % alignment)
        dst.push_back(0);
    auto name = "$data" + std::to_string(dst.size());
    if (pooled)
        *pooled = name;
    define(name, Area::data);
    dst.insert(dst.end(), data.begin(), data.end());
    return name;
}

// Both native formats need the same validated prologue. A frame reserves
// stack space, then optionally saves nonvolatile vector and integer registers.
// The function end is the start symbol plus the exact machine-code length.
void Image::frame(const std::string& name, size_t length, uint8_t allocation_end, unsigned bytes,
                  std::span<const RegisterSave> saves) {
    if (bytes % 16 != 8 || bytes > INT32_MAX || !allocation_end || allocation_end > length)
        throw std::logic_error("unsupported x64 frame");
    size_t count = 0;
    unsigned registers = 0, end = allocation_end;
    for (const auto& save : saves) {
        const auto scale = save.integer ? 8u : 16u;
        const auto index = save.reg + (save.integer ? 16u : 0u);
        const bool allowed = save.integer
                                 ? (save.reg == 3 || (save.reg >= 5 && save.reg <= 7) || save.reg >= 12)
                                 : save.reg >= 6;
        if (!allowed || save.reg > 15 || (registers & (1u << index)) || save.offset % scale ||
            save.offset > bytes || bytes - save.offset < scale || save.end <= end || save.end > length ||
            save.end > 255)
            throw std::logic_error("invalid nonvolatile register save");
        registers |= 1u << index;
        for (size_t i = 0; i < count; ++i)
            if (saves[i].offset < save.offset + scale &&
                save.offset < saves[i].offset + (saves[i].integer ? 8u : 16u))
                throw std::logic_error("overlapping register save");
        ++count;
        end = save.end;
    }
    unwind(name, length, allocation_end, bytes, saves);
}
} // namespace hap::obj

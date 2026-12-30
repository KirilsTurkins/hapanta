#pragma once

#include "object/image.hpp"
#include <algorithm>
#include <span>

namespace hap::gpu::elf {
using obj::Bytes;
using obj::checked;
using obj::put32;
using obj::put64;

struct Part {
    uint32_t name = 0, type = 0, flags = 0, link = 0, info = 0, align = 0, stride = 0, offset = 0;
    Bytes data;
    void header(Bytes& out) const {
        put32(out, name);
        put32(out, type);
        put64(out, flags);
        put64(out, 0);
        put64(out, offset);
        put64(out, data.size());
        put32(out, link);
        put32(out, info);
        put64(out, align);
        put64(out, stride);
    }
};
inline uint32_t append(Bytes& bytes, std::string_view text) {
    const auto at = checked(bytes.size());
    bytes.insert(bytes.end(), text.begin(), text.end());
    bytes.push_back(0);
    return at;
}

// Lay out the common 64-bit ELF section table. Module-specific headers,
// entry points, metadata and program segments belong to the ISA writer.
inline uint32_t layout(Bytes& image, std::span<Part> parts) {
    for (auto& p : parts) {
        if (!p.align)
            continue;
        while (image.size() % p.align)
            image.push_back(0);
        p.offset = checked(image.size());
        image.insert(image.end(), p.data.begin(), p.data.end());
    }
    const auto shoff = checked(image.size());
    for (auto& p : parts)
        p.header(image);
    return shoff;
}

inline void header(Bytes& image, Bytes bytes, uint16_t type, uint16_t machine, uint32_t version,
                   uint32_t flags, uint32_t shoff, uint16_t sections, uint16_t names, uint32_t phoff = 0,
                   uint16_t segments = 0) {
    bytes.resize(16);
    obj::put16(bytes, type);
    obj::put16(bytes, machine);
    put32(bytes, version);
    put64(bytes, 0);
    put64(bytes, phoff);
    put64(bytes, shoff);
    put32(bytes, flags);
    obj::put16(bytes, 64);
    obj::put16(bytes, segments ? 56 : 0);
    obj::put16(bytes, segments);
    obj::put16(bytes, 64);
    obj::put16(bytes, sections);
    obj::put16(bytes, names);
    std::copy(bytes.begin(), bytes.end(), image.begin());
}
} // namespace hap::gpu::elf

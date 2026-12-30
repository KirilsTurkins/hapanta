#include "object/image.hpp"

namespace hap::obj {
namespace {
constexpr std::array<std::string_view, 4> names{".text", ".rdata", ".pdata", ".xdata"};
constexpr std::array<uint32_t, 4> flags{0x60600020, 0x40700040, 0x40300040, 0x40300040};
void short_name(Bytes& b, std::string_view name) {
    if (name.size() > 8)
        throw std::logic_error("COFF inline name too long");
    b.insert(b.end(), name.begin(), name.end());
    b.insert(b.end(), 8 - name.size(), 0);
}
} // namespace

// Windows x64 RUNTIME_FUNCTION / UNWIND_INFO. Store operations in
// reverse order, using the narrowest representable displacement.
void Image::unwind(const std::string& name, size_t length, uint8_t allocation_end, unsigned bytes,
                   std::span<const RegisterSave> saves) {
    const bool small = bytes <= 128;
    const bool wide = bytes / 8 > UINT16_MAX;
    unsigned slots = small ? 1 : wide ? 3 : 2;
    for (const auto& save : saves)
        slots += save.offset / (save.integer ? 8u : 16u) > UINT16_MAX ? 3 : 2;
    const auto end = saves.empty() ? allocation_end : saves.back().end;
    const auto unwind = "$unwind_" + name;
    define(unwind, Area::unwind);
    auto& b = (*this)[Area::unwind].bytes;
    b.insert(b.end(), {1, static_cast<uint8_t>(end), static_cast<uint8_t>(slots), 0});
    // Operations are encoded in reverse prologue order. The near
    // encodings use scaled offsets, the far encodings use byte counts.
    for (size_t i = saves.size(); i-- > 0;) {
        const auto& save = saves[i];
        b.push_back(static_cast<uint8_t>(save.end));
        const unsigned scale = save.integer ? 8 : 16;
        const bool far_save = save.offset / scale > UINT16_MAX;
        const auto operation = (save.integer ? 4u : 8u) + unsigned(far_save);
        b.push_back(static_cast<uint8_t>((save.reg << 4) | operation));
        if (far_save)
            put32(b, save.offset);
        else
            put16(b, static_cast<uint16_t>(save.offset / scale));
    }
    b.push_back(allocation_end);
    b.push_back(static_cast<uint8_t>(small ? ((bytes / 8 - 1) << 4) + 2 : wide ? 0x11 : 1));
    if (wide)
        put32(b, bytes);
    else if (!small)
        put16(b, static_cast<uint16_t>(bytes / 8));
    if (slots & 1)
        put16(b, 0);
    reference(Area::procedures, name, Fixup::rva);
    reference(Area::procedures, name, Fixup::rva, checked(length));
    reference(Area::procedures, unwind, Fixup::rva);
}

Bytes coff(const Image& image) {
    size_t count = image.sections.size();
    while (count > 1 && image.sections[count - 1].bytes.empty())
        --count;
    size_t cursor = 20 + 40 * count;
    Bytes headers;
    for (size_t i = 0; i < count; ++i) {
        const auto& s = image.sections[i];
        const bool extended = s.refs.size() >= 0xffff;
        short_name(headers, names[i]);
        put64(headers, 0);
        put32(headers, checked(s.bytes.size()));
        put32(headers, s.bytes.empty() ? 0 : checked(cursor));
        cursor += s.bytes.size();
        put32(headers, s.refs.empty() ? 0 : checked(cursor));
        cursor += 10 * (s.refs.size() + extended);
        put32(headers, 0);
        put16(headers, static_cast<uint16_t>(extended ? 0xffff : s.refs.size()));
        put16(headers, 0);
        put32(headers, flags[i] | (extended ? 0x01000000u : 0));
    }
    Bytes b;
    put16(b, 0x8664);
    put16(b, static_cast<uint16_t>(count));
    put32(b, 0); // No build timestamp.
    put32(b, checked(cursor));
    put32(b, checked(image.symbols.size()));
    put32(b, 0);
    b.insert(b.end(), headers.begin(), headers.end());
    for (size_t i = 0; i < count; ++i) {
        const auto& s = image.sections[i];
        b.insert(b.end(), s.bytes.begin(), s.bytes.end());
        if (s.refs.size() >= 0xffff) {
            put32(b, checked(s.refs.size() + 1));
            put32(b, 0);
            put16(b, 0);
        }
        for (auto& fix : s.refs) {
            const size_t width = fix.kind == Fixup::address64 ? 8 : 4;
            if (size_t(fix.offset) + width > s.bytes.size() || fix.symbol >= image.symbols.size())
                throw std::logic_error("invalid COFF reference");
            put32(b, fix.offset);
            put32(b, fix.symbol);
            // AMD64 REL32, ADDR32NB and ADDR64 respectively.
            put16(b, fix.kind == Fixup::rel32 ? 4 : fix.kind == Fixup::rva ? 3 : 1);
        }
    }
    if (cursor != b.size())
        throw std::logic_error("COFF symbol table offset");
    Bytes strings;
    for (const auto& sym : image.symbols) {
        if (sym.name.empty() || sym.number > count || (!sym.number && sym.name.starts_with('$')))
            throw std::logic_error("invalid or unresolved object symbol " + sym.name);
        if (sym.name.size() <= 8)
            short_name(b, sym.name);
        else {
            put32(b, 0);
            put32(b, checked(strings.size() + 4));
            strings.insert(strings.end(), sym.name.begin(), sym.name.end());
            strings.push_back(0);
        }
        put32(b, sym.offset);
        put16(b, sym.number);
        put16(b, sym.function ? 0x20 : 0);
        b.push_back(sym.external ? 2 : 3);
        b.push_back(0);
    }
    put32(b, checked(strings.size() + 4));
    b.insert(b.end(), strings.begin(), strings.end());
    checked(b.size());
    return b;
}
} // namespace hap::obj

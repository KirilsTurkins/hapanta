#include "array/binary.hpp"
#include "core/packing.hpp"
#include "core/slice.hpp"
#include "core/text_output.hpp"
#include "core/word_output.hpp"
#include "text/utf8.hpp"

namespace hap::rt {
namespace {
[[noreturn]] void invalid_point(size_t index) {
    throw std::invalid_argument("invalid Unicode scalar at index " + std::to_string(index));
}

// Count leading bytes to allocate exactly once. Even malformed input
// cannot produce extra scalars. Each successful decode consumes exactly
// one leading byte, and the next failure reports its original offset.
V read_points(Kind target, std::string_view input) {
    auto result = word_output(Kind::u32, vector_shape(scalar_count(input)));
    auto& dst = result.write<Characters>();
    size_t row = 0;
    for (size_t offset = 0; offset < input.size();) {
        if (input.size() - offset >= 8) {
            uint64_t word;
            std::memcpy(&word, input.data() + offset, 8);
            if (!(word & UINT64_C(0x8080808080808080))) {
                for (unsigned j = 0; j < 8; ++j)
                    dst[row + j] = static_cast<unsigned char>(input[offset + j]);
                offset += 8;
                row += 8;
                continue;
            }
        }
        const auto code = scalar_at(input, offset);
        if (code < 0)
            throw std::invalid_argument("invalid UTF-8 at byte " + std::to_string(offset));
        dst[row++] = static_cast<uint32_t>(code);
    }
    result.kind = target;
    return result;
}

// Source text is UTF-8. Both char and u32 arrays hold a contiguous
// scalar per word, including U+0000. Only char promises valid scalars.
V points(Kind target, const V& source) {
    if (source.kind == Kind::text) {
        if (!source.scalar())
            throw std::invalid_argument("expected one text");
        if (source.form)
            return form(target, vector_shape(unknown));
        return read_points(target, string(source));
    }
    if (source.form)
        return form(target, source.shape);
    if (source.kind == Kind::u32) {
        auto words = elements<uint32_t>(source);
        for (size_t i = 0; i < words.size(); ++i)
            if (!valid_scalar(words[i]))
                invalid_point(i);
    }
    auto result = materialize(source);
    result.kind = target;
    return result;
}
std::string_view positional_bytes(const V& data) {
    if (data.form || data.shape.size() != 1)
        throw std::invalid_argument("expected vector");
    if (named(data.shape))
        throw std::invalid_argument("expected a positional vector");
    return byte_view(data);
}

// The throwing and checked readings agree on malformed sequences, including
// the offset of a lead byte whose continuation is missing at end of input.
V read_utf8(const V& data, std::string_view input, size_t& bad) {
    if (const auto* original = whole_text(data))
        return {Kind::text, {}, false, original->owner};
    bad = invalid_utf8(input);
    if (bad != input.npos)
        return {};
    return generate_text(input.size(), [&](uint8_t* dst) {
        if (!input.empty())
            std::memcpy(dst, input.data(), input.size());
        return input.size();
    });
}

V join_points(const V& source) {
    if (source.shape.size() != 1 || named(source.shape))
        throw std::invalid_argument("text ⊥ expects a positional vector");
    if (source.form)
        return form(Kind::text);
    if (source.kind == Kind::u8) {
        auto bad = std::string_view::npos;
        auto word = read_utf8(source, byte_view(source), bad);
        if (!word.payload)
            throw std::invalid_argument("invalid UTF-8 at byte " + std::to_string(bad));
        return word;
    }
    if (source.kind != Kind::character && source.kind != Kind::u32)
        throw std::invalid_argument("text ⊥ expects char, u32 or u8");
    auto words = elements<uint32_t>(source);
    size_t bytes = words.size();
    for (size_t i = 0; i < words.size(); ++i) {
        const auto cp = words[i];
        if (source.kind != Kind::character && !valid_scalar(cp))
            invalid_point(i);
        bytes += (cp >= 0x80) + (cp >= 0x800) + (cp >= 0x10000);
    }
    return generate_text(bytes, [&](uint8_t* dst) {
        size_t offset = 0;
        for (auto cp : words)
            offset += write_scalar(cp, dst + offset);
        return offset;
    });
}
} // namespace

HAP_ENTRY P hp_utf8(P, P data, Site tags, Site site) {
    return result(site, [&] {
        auto bad = std::string_view::npos;
        auto word = read_utf8(*data, positional_bytes(*data), bad);
        if (word.payload)
            return tag(tags, std::move(word));
        return tag(tags + std::strlen(tags) + 1, natural(bad));
    });
}
HAP_ENTRY uint64_t hp_utf8_guard(P, P data, uint64_t decoded, Site site) {
    return at(site, [&] {
        auto input = positional_bytes(*data);
        const bool valid = whole_text(*data) || invalid_utf8(input) == input.npos;
        return uint64_t(valid == bool(decoded));
    });
}
HAP_ENTRY P hp_utf8_test(P, P data, uint64_t decoded, Site site) {
    return keep(flag(hp_utf8_guard(nullptr, data, decoded, site) != 0));
}

V decode_text(const V& target, const V& data) {
    if (!target.scalar())
        throw std::invalid_argument("⊥ requires a scalar target form");
    if (target.kind == Kind::text)
        return join_points(data);
    if (target.kind == Kind::character && data.kind != Kind::text && data.kind != Kind::u32)
        throw std::invalid_argument("char ⊥ expects text or u32");
    return points(target.kind, data);
}

HAP_ENTRY P hp_utf8_points(P target, P data, Site encode, Site decode) {
    if (!data->form && data->shape.size() == 1 && !named(data->shape) && target->form && target->scalar() &&
        (target->kind == Kind::character || target->kind == Kind::u32)) {
        if (data->kind == Kind::u8)
            return result(encode, [&] { return read_points(target->kind, byte_view(*data)); });
        if (data->kind == Kind::character || data->kind == Kind::u32)
            return result(encode, [&] { return points(target->kind, *data); });
    }
    auto joined = at(encode, [&] { return join_points(*data); });
    return result(decode, [&] { return decode_text(*target, joined); });
}
} // namespace hap::rt

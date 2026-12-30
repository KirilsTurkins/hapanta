#include "array/binary.hpp"
#include "common/binary.hpp"
#include "core/algorithm.hpp"
#include "core/byte_output.hpp"
#include "core/word_output.hpp"
#include "core/slice.hpp"

#include <bit>
#include <cstring>

namespace hap::rt {
namespace {
// These kernels operate on object representations. Never load a floating
// point value into the arithmetic unit, even for an unaligned source.
using Swap = void (HAPANTA_CALL *)(const void*, void*, size_t, size_t);
static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(float) == 4 && sizeof(double) == 8);

void transfer(const void* input, void* output, size_t bytes, size_t width, Swap swap, bool little) {
    if (!bytes)
        return;
    if (little || width == 1)
        return (void)std::memcpy(output, input, bytes);
    if (swap)
        return swap(input, output, bytes, width);
    auto src = static_cast<const uint8_t*>(input);
    auto dst = static_cast<uint8_t*>(output);
    for (size_t i = 0; i < bytes; i += width)
        std::reverse_copy(src + i, src + i + width, dst + i);
}

V pack(const V& data, Swap swap, bool little) {
    if (data.kind == Kind::text && data.scalar()) {
        if (data.form)
            return form(Kind::u8, vector_shape(unknown));
        auto bytes = byte_vector(string(data));
        if (little) {
            auto& out = bytes.write<Bytes>();
            std::reverse(out.begin(), out.end());
        }
        return bytes;
    }
    const auto width = binary_width(spelling(data.kind));
    if (!width)
        throw std::invalid_argument("⊤ requires a fixed-width integer, float or one text");
    auto shape = byte_shape(data.shape, width);
    if (data.form)
        return form(Kind::u8, std::move(shape));
    if (data.kind == Kind::u8 && !borrowed(data))
        return {Kind::u8, std::move(shape), false, data.payload};
    auto out = byte_output(Kind::u8, std::move(shape));
    transfer(input_data(data), out.write<Bytes>().data(), out.size(), width, swap, little);
    return out;
}

bool binary_form(const V& x) {
    return x.form && (fixed(x.kind) || floating(x.kind));
}
V read_storage(Kind kind, Shape shape, const void* source, size_t bytes, Swap swap, bool little) {
    auto out = word_output(kind, std::move(shape));
    transfer(source, writable_words(out), bytes, binary_width(spelling(kind)), swap, little);
    return out;
}

V unpack(const V& target, const V& data, Swap swap, bool little) {
    if (target.form &&
        (target.kind == Kind::text || target.kind == Kind::character ||
         (target.kind == Kind::u32 && (data.kind == Kind::text || data.kind == Kind::character))))
        return decode_text(target, data);
    if (!binary_form(target))
        return decode_radix(target, materialize(data));
    if (!target.scalar())
        throw std::invalid_argument("⊥ requires a scalar binary form");
    const auto width = binary_width(spelling(target.kind));
    if (data.kind != Kind::u8 || data.scalar() ||
        (data.shape.back().length != width && !(data.form && data.shape.back().length == unknown)))
        throw std::invalid_argument("⊥ requires a trailing axis of " + std::to_string(width) + " bytes");
    Shape shape(data.shape.begin(), data.shape.end() - 1);
    if (data.form)
        return form(target.kind, std::move(shape));
    if (target.kind == Kind::u8 && !borrowed(data))
        return {Kind::u8, std::move(shape), false, data.payload};
    return read_storage(target.kind, std::move(shape), input_data(data), data.size(), swap, little);
}

V reverse_rows(const V& fn, const V& data, Site site) {
    if (data.kind == Kind::u8 && !data.scalar()) {
        if (data.form)
            return data;
        auto out = byte_output(Kind::u8, data.shape);
        const auto src = elements<uint8_t>(data);
        auto dst = out.write<Bytes>().data();
        const auto width = data.shape.back().length;
        for (size_t i = 0; i < src.size(); i += width)
            std::reverse_copy(src.data() + i, src.data() + i + width, dst + i);
        return out;
    }
    auto original = materialize(data);
    return map_rank(fn, nullptr, &original, 1, 1, site);
}
} // namespace

HAP_ENTRY P hp_reinterpret(P target, P data, Site encode, Site decode) {
    // Text is already a scalar UTF-8 value. Publish a new handle so
    // normal retirement can release the original one independently.
    if (data->kind == Kind::text && !data->form && data->scalar() && target->form &&
        target->kind == Kind::text && target->scalar())
        return keep(*data);
    const auto width = binary_width(spelling(data->kind));
    if (width && binary_form(*target) && target->scalar() && width == binary_width(spelling(target->kind))) {
        // Even when eliminating both operations, preserve rank and volume
        // checks from the transient byte shape before observing its bits.
        if (data->form || data->shape.size() >= 128)
            at(encode, [&] { return byte_shape(data->shape, width); });
        return result(decode, [&] {
            if (data->kind == target->kind)
                return materialize(*data);
            if (data->form)
                return form(target->kind, data->shape);
            return read_storage(target->kind, data->shape, input_data(*data), data->size() * width, nullptr,
                                true);
        });
    }
    auto packed = at(encode, [&] { return pack(*data, nullptr, false); });
    return result(decode, [&] { return unpack(*target, packed, nullptr, false); });
}

HAP_ENTRY P hp_pack_bytes(P, P data, P, Site site) {
    return result(site, [&] { return pack(*data, nullptr, false); });
}
HAP_ENTRY P hp_pack_swap(P, P data, Swap swap, Site site) {
    return result(site, [&] { return pack(*data, swap, false); });
}
HAP_ENTRY P hp_pack_little(P, P data, P, Site site) {
    return result(site, [&] { return pack(*data, nullptr, true); });
}
HAP_ENTRY P hp_decode(P target, P data, P, Site site) {
    return result(site, [&] { return unpack(*target, *data, nullptr, false); });
}
HAP_ENTRY P hp_decode_swap(P target, P data, Swap swap, Site site) {
    return result(site, [&] { return unpack(*target, *data, swap, false); });
}
HAP_ENTRY P hp_reverse_rows(P fn, P data, P, Site site) {
    return result(site, [&] { return reverse_rows(*fn, *data, site); });
}
HAP_ENTRY P hp_decode_little(P target, P data, P fn, Site reverse_site) {
    const auto site = reverse_site + std::strlen(reverse_site) + 1;
    if (binary_form(*target) && data->kind == Kind::u8 && !data->scalar())
        return result(site, [&] { return unpack(*target, *data, nullptr, true); });
    auto reversed = at(reverse_site, [&] { return reverse_rows(*fn, *data, reverse_site); });
    return result(site, [&] { return unpack(*target, reversed, nullptr, false); });
}
} // namespace hap::rt

#include "common/row_output.hpp"
#include "core/byte_output.hpp"
#include "core/text_output.hpp"

#include <bit>
#include <cstring>
#ifdef __aarch64__
#include <arm_neon.h>
#else
#include <emmintrin.h>
#endif

namespace hap::rt {
namespace {
using Row = uint8_t*(HAPANTA_CALL*)(const char*, size_t, uint8_t*);

// ASCII input proves that every selected byte range is valid UTF-8.
// The scalar implementation still handles arbitrary Unicode. Count
// delimiters during the same bounded pass for the allocation proof.
bool inspect(std::string_view input, int split, size_t& count) {
    size_t i = 0;
#ifdef __aarch64__
    const auto delimiter = vdupq_n_u8(static_cast<uint8_t>(split));
    auto high = vdupq_n_u8(0);
    for (; i + 16 <= input.size(); i += 16) {
        const auto part = vld1q_u8(reinterpret_cast<const uint8_t*>(input.data() + i));
        high = vorrq_u8(high, part);
        if (split >= 0)
            count += vaddvq_u8(vshrq_n_u8(vceqq_u8(part, delimiter), 7));
    }
    if (vmaxvq_u8(high) >= 128)
        return false;
#else
    auto delimiter = _mm_set1_epi8(static_cast<char>(split));
    auto high = _mm_setzero_si128();
    for (; i + 16 <= input.size(); i += 16) {
        auto part = _mm_loadu_si128(reinterpret_cast<const __m128i*>(input.data() + i));
        high = _mm_or_si128(high, part);
        if (split >= 0)
            count += std::popcount(unsigned(_mm_movemask_epi8(_mm_cmpeq_epi8(part, delimiter))));
    }
    if (_mm_movemask_epi8(high))
        return false;
#endif
    for (; i < input.size(); ++i) {
        unsigned char c = input[i];
        if (c >= 128)
            return false;
        if (int(c) == split)
            ++count;
    }
    return true;
}

P rows(P data, Row kernel, RowOutput spec) {
    using Input = RowOutput::Input;
    if (data->form)
        return nullptr;
    const Strings* lines = nullptr;
    std::string_view flat;
    size_t count = 1, bytes = 0;
    if (spec.input == Input::rows) {
        if (data->kind != Kind::text || data->shape.size() != 1 || named(data->shape) || !data->size())
            return nullptr;
        lines = &data->get<Strings>();
        count = lines->size();
        for (const auto& line : *lines) {
            if (line.size() > SIZE_MAX - bytes || !inspect(line, -1, count))
                return nullptr;
            bytes += line.size();
        }
    } else {
        if (spec.input == Input::bytes) {
            if (data->kind != Kind::u8 || data->shape.size() != 1 || named(data->shape))
                return nullptr;
            flat = byte_view(*data);
        } else {
            if (data->kind != Kind::text || !data->scalar())
                return nullptr;
            flat = string(*data);
        }
        bytes = flat.size();
        if (!inspect(flat, int(spec.split), count))
            return nullptr;
    }

    // Large overestimates use the ordinary allocation schedule.
    constexpr size_t limit = 128u << 20;
    const auto fixed = spec.bias + size_t(spec.separator != 0);
    if ((fixed && count > limit / fixed) || (spec.scale && bytes > (limit - count * fixed) / spec.scale))
        return nullptr;
    const auto capacity = count * fixed + bytes * spec.scale + sizeof(uint64_t);
    const auto fill = [&](uint8_t* dst) {
        auto* next = dst;
        size_t start = 0;
        for (size_t i = 0; i < count; ++i) {
            if (i && spec.separator)
                *next++ = uint8_t(spec.separator - 1);
            if (lines) {
                const auto& line = (*lines)[i];
                next = kernel(line.data(), line.size(), next);
            } else {
                const auto end = i + 1 == count ? flat.size() : flat.find(char(spec.split), start);
                if (end == flat.npos)
                    throw std::logic_error("inconsistent row count");
                next = kernel(flat.empty() ? "" : flat.data() + start, end - start, next);
                start = end + 1;
            }
            if (!next)
                return std::string::npos;
        }
        return size_t(next - dst);
    };
    if (!spec.bytes) {
        auto out = generate_text(capacity, fill);
        return out.payload ? keep(std::move(out)) : nullptr;
    }
    auto out = byte_output(Kind::u8, vector_shape(capacity));
    auto& buffer = out.write<Bytes>();
    const auto size = fill(buffer.data());
    if (size == std::string::npos)
        return nullptr;
    buffer.resize(size);
    out.shape[0].length = size;
    return keep(std::move(out));
}
} // namespace

HAP_ENTRY P hp_try_rows(P, P input, Row kernel, Site site, uint64_t layout) {
    return at(site, [&] { return rows(input, kernel, RowOutput::read(layout)); });
}
} // namespace hap::rt

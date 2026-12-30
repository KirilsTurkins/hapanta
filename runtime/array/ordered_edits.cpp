#include "core/algorithm.hpp"
#include "core/inputs.hpp"
#include "core/slice.hpp"

namespace hap::rt {
namespace {
using Loop = bool (HAPANTA_CALL *)(const uint8_t*, size_t, uint8_t*, uint8_t*);
}
// The active state and all emitted bytes stay private until the last
// step succeeds. Unaligned little-endian words are accessed as bytes by
// C++ and by explicitly unaligned-capable native x64 instructions.
HAP_ENTRY P hp_try_ordered_edits(P left, P right, Loop run, Site site, uint64_t layout, Site inputs) {
    return at(site, [&]() -> P {
        auto source = projected(left, right, inputs);
        auto count = projected(left, right, inputs);
        uint64_t n;
        if (!source || source->kind != Kind::u8 || source->shape.size() != 1 || named(source->shape) ||
            !count || !count->scalar() || count->kind != Kind::integer ||
            !count->get<Numbers>().front().n.fits_unsigned(n) || arena.depth + 32 >= call_depth_limit)
            return nullptr;

        const auto cells = size_t(layout & 65535), first = size_t((layout >> 16) & 65535),
                   stride = size_t((layout >> 32) & 65535);
        const auto output = layout >> 48;
        auto raw = elements<uint8_t>(*source);
        if (cells > raw.size() || first > raw.size() || n > (raw.size() - first) / stride)
            return nullptr;
        const size_t records = output == 1 ? 0 : n;
        const size_t bytes = cells * 2;
        Bytes result(records + bytes);
        auto words = result.data() + (output == 3 ? 0 : records);
        auto trace = result.data() + (output == 3 ? bytes : 0);
        for (size_t i = 0; i < cells; ++i)
            words[2 * i] = raw[i];
        if (n && !run(raw.data() + first, n, trace, words))
            return nullptr;
        if (output == 0)
            result.resize(records);
        const auto length = result.size();
        return keep(stored(Kind::u8, std::move(result), vector_shape(length)));
    });
}
} // namespace hap::rt

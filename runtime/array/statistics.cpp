#include "common/statistics.hpp"
#include "array/scalar.hpp"
#include <algorithm>
#include <cstring>
#include "core/algorithm.hpp"
#include "core/inputs.hpp"
#include "core/slice.hpp"

namespace hap::rt {
namespace {
using Evaluate = bool (HAPANTA_CALL *)(const void* const*, size_t, size_t, StatisticsFrame*);

// The descriptor only requests a representation for an entire pair
// of one-dimensional columns. Both owners must provide it, including
// the correct byte offset for a borrowed slice. Check every arithmetic
// bound before passing a non-dword address to the generated entry.
bool compact_pair(StatisticsFormat format, const V* const* inputs, const void** planes, size_t columns,
                  StatisticsFrame& out) {
    if (format == StatisticsFormat::native || columns < 32)
        return false;
    const auto x = out.upper[0], y = out.upper[1];
    unsigned bytes = 1;
    switch (format) {
    case StatisticsFormat::byte_products:
        // PMADDUBSW is signed-saturating. Every adjacent pair fits
        // and so does every prefix of the product and marginal sums.
        if (x > 127 || y > 127 || uint64_t(x) * y * columns > INT32_MAX)
            return false;
        break;
    case StatisticsFormat::byte_selection:
        if (x > 255 || y > 255 || uint64_t(std::max(x, y)) * columns > INT32_MAX)
            return false;
        break;
    case StatisticsFormat::word_squares:
        if (x > 32767 || y > 32767)
            return false;
        bytes = 2;
        break;
    default:
        return false;
    }
    for (unsigned j = 0; j < 2; ++j) {
        const auto& input = *inputs[j];
        const auto* part = borrowed(input);
        auto* owner = part ? part->owner.get() : input.payload.get();
        auto* data = static_cast<const uint8_t*>(owner->compact_data(bytes));
        if (!data)
            return false;
        planes[j] = data + (part ? part->first * bytes : 0);
    }
    const auto tail = columns * bytes % 32;
    if (tail)
        std::memset(reinterpret_cast<uint8_t*>(out.tail) + 32 - tail, 0xff, tail);
    out.packed = bytes;
    return true;
}
bool evaluate(P left, P right, Evaluate run, uint64_t layout, Site inputs, IntegerSlot& answer) {
    const auto shape = StatisticsShape::read(layout);
    const uint64_t limit = layout >> 32;
    StatisticsFrame out{};
    const void* planes[3]{};
    const V* sources[3]{};
    size_t rows = 0, columns = 0;
    if (arena.depth + 64 >= call_depth_limit)
        return false;
    uint8_t offsets[3]{};
    for (unsigned i = 0; i < shape.planes; ++i) {
        if (*inputs == repeat_plane) {
            if (!i)
                return false;
            ++inputs;
            offsets[i] = uint8_t(*inputs++);
            sources[i] = sources[i - 1];
            out.upper[i] = out.upper[i - 1];
            continue;
        }
        auto x = projected(left, right, inputs);
        offsets[i] = uint8_t(*inputs++);
        if (!x || x->kind != Kind::i32 || x->shape.size() != shape.rank || named(x->shape))
            return false;
        auto h = shape.rank == 2 ? x->shape.front().length : 1;
        auto w = x->shape.back().length;
        if (i == 0) {
            if (h <= shape.rows || h < 2 * shape.rows || w < shape.columns + 8 || w < 2 * shape.columns ||
                x->size() > INT32_MAX)
                return false;
            rows = h - shape.rows;
            columns = w - shape.columns;
            out.stride = w;
        } else if (h != rows + shape.rows || w != out.stride)
            return false;
        const auto* part = borrowed(*x);
        out.upper[i] = (part ? part->owner : x->payload)->i32_upper();
        sources[i] = x;
    }
    for (unsigned i = 0; i < shape.constants; ++i) {
        auto x = projected(left, right, inputs);
        auto offset = uint8_t(*inputs++);
        if (!x || x->kind != Kind::i32 || x->shape.size() != 1 || named(x->shape) || x->size() <= offset)
            return false;
        auto item = elements<int32_t>(*x)[offset];
        if (uint64_t(item < 0 ? -int64_t(item) : item) > limit)
            return false;
        out.constants[i] = item;
    }
    if (shape.parameter) {
        auto x = projected(left, right, inputs);
        if (!x || x->kind != Kind::integer || !x->scalar() ||
            !x->get<Numbers>().front().n.fits_signed(out.parameter))
            return false;
    }
    const auto format = StatisticsFormat((layout >> 29) & 7);
    if (shape.planes != 2 || shape.rank != 1 || !compact_pair(format, sources, planes, columns, out)) {
        const int32_t* base = nullptr;
        for (unsigned i = 0; i < shape.planes; ++i) {
            if (!i || sources[i] != sources[i - 1])
                base = elements<int32_t>(*sources[i]).data();
            planes[i] = base + offsets[i] * out.stride;
        }
        if (shape.previous)
            for (unsigned i = 1; i < 8; i++)
                out.first[i] = static_cast<const int32_t*>(planes[0])[i - 1];
        // An overlapping last pack reuses valid cells but only the
        // final lanes contribute to the answer.
        for (unsigned i = 8 - unsigned(columns % 8); i < 8; i++)
            out.tail[i] = -1;
    }
    if (!run(planes, columns, rows, &out) || out.input_bits > limit ||
        out.term_bits * rows * columns > uint64_t(INT32_MAX))
        return false;
    answer = shape.exact ? IntegerSlot{nullptr, out.scalar[0]} : IntegerSlot::i32(int32_t(out.scalar[0]));
    return true;
}
} // namespace

bool statistics_method(uintptr_t address, Site wire, P left, P right, IntegerSlot& answer) {
    uint64_t layout;
    std::memcpy(&layout, wire, sizeof(layout));
    return evaluate(left, right, reinterpret_cast<Evaluate>(address), layout, wire + sizeof(layout), answer);
}

HAP_ENTRY P hp_try_statistics(P left, P right, Evaluate run, Site site, uint64_t layout, Site inputs) {
    return at(site, [&]() -> P {
        IntegerSlot answer;
        return evaluate(left, right, run, layout, inputs, answer) ? answer.publish() : nullptr;
    });
}
} // namespace hap::rt

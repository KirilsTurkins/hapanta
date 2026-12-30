#include "core/algorithm.hpp"
#include "core/reduction.hpp"
#include "core/loops.hpp"

#include <cstring>

namespace hap::rt {
namespace {
constexpr size_t tile = 4096;
enum class Output { map, sum, scan };
Site next(Site s) {
    return s + std::strlen(s) + 1;
}

struct CheckedInput {
    const int32_t* a;
    const int32_t* b;
    bool uniform;
    Checked map;
    size_t size;
    Site origin;

    uint64_t run(size_t first, int32_t* dst, size_t count) const {
        return map(a && !uniform ? a + first : a, b + first, dst, count);
    }
    // A checked native map stops at the first failing cell. Separate
    // statements stop at the first failing operation across all cells.
    // In the rare failure path only later cells can displace our best
    // (operation,index) pair. There is no need to redo earlier cells.
    [[noreturn]] void diagnose(uint64_t error, size_t start) const {
        size_t index = start + size_t(error >> 16);
        auto best = unsigned(error & 65535);
        const Site table = next(next(origin));
        unsigned first = 1;
        while (!table[first - 1])
            ++first;
        alignas(64) int32_t scratch[tile];
        for (auto i = index + 1; best > first && i < size;) {
            const size_t count = std::min(tile, size - i);
            const auto code = run(i, scratch, count);
            if (!code)
                i += count;
            else {
                i += size_t(code >> 16);
                if (auto step = unsigned(code & 65535); step < best) {
                    best = step;
                    index = i;
                }
                ++i;
            }
        }
        auto where = table;
        for (unsigned j = 1; j < best; ++j)
            where = next(where);
        fault(where, "i32 overflow", index);
    }

    template <bool scan> void reduce(Checked fold, int32_t* dst) const {
        // Reserve one preceding lane for carry. The generated reducer
        // checks it together with the actual terms. Scan uses its output
        // directly, with the previous block's final element as the carry.
        alignas(64) int32_t temp[scan ? 1 : tile + 16];
        int32_t carry = 0;
        size_t failure = unknown;
        for (size_t i = 0; i < size; i += tile) {
            const auto count = std::min(tile, size - i);
            auto* values = scan ? dst + i : temp + 16;
            if (const auto code = run(i, values, count))
                diagnose(code, i);
            // Any later producer failure outranks an earlier fold failure.
            if (failure != unknown)
                continue;
            const size_t prior = i != 0;
            if constexpr (!scan)
                if (prior)
                    values[-1] = carry;
            auto* base = values - prior;
            if (const auto error = fold(nullptr, base, scan ? base : &carry, count + prior))
                failure = i + size_t(error >> 16) - prior;
        }
        if (failure != unknown)
            fault(next(origin), "i32 overflow", failure);
        if constexpr (!scan)
            *dst = carry;
    }
};

template <Output output, bool uniform>
P chain(P a, P b, Checked map, Site sites, Checked fold = nullptr, Checked moments = nullptr) {
    return result(sites, [&] {
        if (b->kind != Kind::i32 || b->scalar() || (!a && uniform) ||
            (a && (a->kind != Kind::i32 || a->scalar() != uniform)))
            throw std::logic_error("inconsistent checked chain");
        auto frame = a ? agree(a->shape, b->shape) : b->shape;
        if constexpr (output != Output::map)
            if (frame.size() != 1)
                throw std::logic_error("expected a checked vector");
        auto shape = output == Output::sum ? Shape{} : frame;
        if (b->form || (a && a->form))
            return form(Kind::i32, shape);
        if (frame != b->shape || (a && !uniform && frame != a->shape))
            throw std::logic_error("unexpected checked broadcast");
        auto out = allocate(form(Kind::i32), shape);
        auto dst = out.write<Ints>().data();
        if constexpr (output == Output::sum)
            if (moments && b->size() >= 32 && reduce_i32(moments, *b, dst, b->size()))
                return out;
        CheckedInput x{
            a ? a->get<Ints>().data() : nullptr, b->get<Ints>().data(), uniform, map, b->size(), sites};
        if constexpr (output == Output::map) {
            if (auto error = loops::checked(map, x.a, x.b, dst, x.size, uniform))
                x.diagnose(error, 0);
        } else
            x.reduce<output == Output::scan>(fold, dst);
        return out;
    });
}
} // namespace
#define CHAIN(name, uniform)                                                                                 \
    HAP_ENTRY P hp_chain_map_##name(P a, P b, Checked code, Site sites) {                                   \
        return chain<Output::map, uniform>(a, b, code, sites);                                               \
    }                                                                                                        \
    HAP_ENTRY P hp_chain_sum_##name(P a, P b, Checked code, Site sites, Checked fold) {                     \
        return chain<Output::sum, uniform>(a, b, code, sites, fold);                                         \
    }                                                                                                        \
    HAP_ENTRY P hp_chain_scan_##name(P a, P b, Checked code, Site sites, Checked fold) {                    \
        return chain<Output::scan, uniform>(a, b, code, sites, fold);                                        \
    }
CHAIN(i32, false)
CHAIN(uniform_i32, true)
#undef CHAIN
HAP_ENTRY P hp_chain_sum_moments_i32(P a, P b, Checked code, Site sites, Checked fold, Checked moments) {
    return chain<Output::sum, false>(a, b, code, sites, fold, moments);
}
} // namespace hap::rt

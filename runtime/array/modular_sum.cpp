#include "core/slice.hpp"
#include "core/algorithm.hpp"
#include "core/reduction.hpp"
#include <numeric>
#include <bit>

namespace hap::rt {
HAP_ENTRY P hp_try_modular_sum(P extent, P data, Checked sum, Site site, uint64_t layout) {
    return at(site, [&]() -> P {
        if (extent->form || extent->kind != Kind::integer || !extent->scalar() || data->form ||
            data->kind != Kind::i32 || data->shape.size() != 1 || named(data->shape))
            return nullptr;
        uint64_t n;
        if (!extent->get<Numbers>().front().n.fits_unsigned(n) || !n || n > data->size() || n > INT32_MAX)
            return nullptr;
        const auto stride = int64_t(std::bit_cast<int32_t>(uint32_t(layout)));
        const auto offset = int64_t(std::bit_cast<int32_t>(uint32_t(layout >> 32)));
        const auto g = std::gcd(stride, int64_t(n));
        int32_t result;
        if (g == 1 && reduce_i32(sum, *data, &result, n))
            return keep(stored(Kind::i32, Ints{result}));
        auto xs = elements<int32_t>(*data);

        // The visited residue class is offset mod g, each member g
        // times. Bounding both signs separately proves every possible
        // source prefix, even if the answer alone would fit by cancellation.
        int64_t positive = 0, negative = 0;
        for (auto i = (offset % g + g) % g; i < int64_t(n); i += g) {
            int64_t x = xs[size_t(i)];
            (x < 0 ? negative : positive) += x;
        }
        positive *= g;
        negative *= g;
        if (positive > INT32_MAX || negative < INT32_MIN)
            return nullptr;
        return keep(stored(Kind::i32, Ints{int32_t(positive + negative)}));
    });
}
} // namespace hap::rt

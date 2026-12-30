#include "array/keys.hpp"
#include "common/order.hpp"
#include "core/algorithm.hpp"
#include "core/inputs.hpp"
#include "core/slice.hpp"

namespace hap::rt {
namespace {
using Evaluate = int64_t (HAPANTA_CALL *)(const int32_t*, size_t, void*, const OrderFrame*);
bool column(P x) {
    return x && x->kind == Kind::i32 && x->shape.size() == 1 && !named(x->shape) && x->size() &&
           x->size() <= INT32_MAX;
}
template <class Range> uint64_t bounds(const Range& xs, OrderFrame& frame) {
    auto lo = xs.front(), hi = lo;
    for (auto x : xs) {
        lo = std::min(lo, x);
        hi = std::max(hi, x);
    }
    frame.bias = lo;
    return uint64_t(int64_t(hi) - lo) + 1;
}
} // namespace

HAP_ENTRY P hp_try_order(P left, P right, Evaluate run, Site site, uint64_t layout, Site inputs) {
    return at(site, [&]() -> P {
        using enum OrderQuery;
        auto data = projected(left, right, inputs);
        if (!column(data) || arena.depth + 4 >= call_depth_limit)
            return nullptr;
        auto kind = OrderQuery(layout & 255);
        auto xs = elements<int32_t>(*data);
        size_t n = xs.size();
        OrderFrame frame{};
        if (kind == first || kind == boundaries) {
            auto probes = projected(left, right, inputs);
            if (!column(probes))
                return nullptr;
            frame.probes = elements<int32_t>(*probes).data();
            frame.count = probes->size();
        }
        if (layout & (1u << 9)) {
            auto extent = projected(left, right, inputs);
            uint64_t count;
            if (!extent || extent->kind != Kind::integer || !extent->scalar() ||
                !extent->get<Numbers>().front().n.fits_unsigned(count) || count != n)
                return nullptr;
        }

        // All scratch belongs to this invocation. The original arrays
        // stay immutable, including when a speculative index is declined.
        std::vector<uint32_t> scratch;
        std::vector<int32_t> dense;
        if (kind == boundaries) {
            const auto span = int64_t(xs.back()) - xs.front() + 1;
            if (span <= 0 || span > std::min<int64_t>(1 << 22, 8 * int64_t(n) + 256))
                return nullptr;
            frame.bias = xs.front();
            frame.range = uint32_t(span);
            scratch.resize(frame.range + 1);
        } else if (kind == distinct) {
            frame.range = 8192;
            frame.bias = xs.front() & -int32_t(frame.range);
            scratch.resize(frame.range / 4);
        } else if (kind == rising || kind == discordance) {
            auto span = bounds(xs, frame);
            if (kind == discordance && span > std::max<size_t>(4096, 4 * n)) {
                // Preserve both order and ties on a sparse signed domain.
                auto positions = permutation(*data, false);
                dense.resize(n);
                int32_t rank = 0, previous = xs[positions.front()];
                for (auto i : positions) {
                    rank += previous != xs[i];
                    previous = xs[i];
                    dense[i] = rank;
                }
                frame.bias = 0;
                span = uint64_t(rank) + 1;
            }
            if (kind == rising && span > 256) {
                // Full-width lower-bound search compares the original
                // signed keys and uses at most one tail per input.
                frame.range = 0;
                scratch.resize(n);
            } else {
                if (span > INT32_MAX)
                    return nullptr;
                frame.range = uint32_t(span);
                auto words = kind == rising ? 8u : std::max(136u, frame.range + 1);
                scratch.resize(words);
            }
        }
        auto result = run(dense.empty() ? xs.data() : dense.data(), n, scratch.data(), &frame);
        if (result < 0)
            return nullptr;
        if (kind == rising)
            return keep(stored(Kind::i32, Ints{int32_t(result)}));
        return keep(integer(result));
    });
}
} // namespace hap::rt

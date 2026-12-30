#include "core/filter.hpp"

#include <bit>
#include <type_traits>

namespace hap::rt {
namespace {
enum class Use { values, count, sum, tree, any, all, odd };
using namespace selection;

constexpr size_t block = 512;
template <class T> T ordered(Filter<T> code, const T* threshold, const std::vector<T>& input, Site site) {
    alignas(64) T scratch[block];
    Ordered<T> sum;
    for (size_t i = 0; i < input.size(); i += block) {
        const auto n = std::min(block, input.size() - i);
        const auto kept = code(threshold, input.data() + i, scratch, n);
        if (kept > n)
            throw std::logic_error("filter returned an invalid size");
        for (size_t j = 0; j < kept; ++j)
            sum.append(scratch[j], site);
    }
    return sum.total;
}

template <class T> T pairwise(Filter<T> code, const T* threshold, const std::vector<T>& input) {
    // Pack by the number of matches, independent of input boundaries.
    // Complete power-of-two groups form aligned subtrees. Fold the last
    // incomplete group into the forest from its smallest subtree up.
    static_assert(std::has_single_bit(block) && std::is_floating_point_v<T>);
    alignas(64) T scratch[block * 2];
    T levels[sizeof(size_t) * 8];
    size_t pending = 0, groups = 0;
    auto reduce = [&](size_t n) {
        while (n > 1) {
            for (size_t j = 0; j < n / 2; ++j)
                scratch[j] = scratch[2 * j] + scratch[2 * j + 1];
            if (n & 1)
                scratch[n / 2] = scratch[n - 1];
            n = (n + 1) / 2;
        }
        return scratch[0];
    };
    for (size_t i = 0; i < input.size(); i += block) {
        const auto n = std::min(block, input.size() - i);
        const auto kept = code(threshold, input.data() + i, scratch + pending, n);
        if (kept > n)
            throw std::logic_error("filter returned an invalid size");
        pending += kept;
        if (pending >= block) {
            T sum = reduce(block);
            unsigned level = 0;
            while ((groups >> level) & 1) {
                sum = levels[level] + sum;
                ++level;
            }
            levels[level] = sum;
            ++groups;
            pending -= block;
            std::copy_n(scratch + block, pending, scratch);
        }
    }
    bool seen = pending != 0;
    T answer = seen ? reduce(pending) : T{};
    for (unsigned j = 0; groups; ++j, groups >>= 1)
        if (groups & 1) {
            answer = seen ? levels[j] + answer : levels[j];
            seen = true;
        }
    return answer;
}

// A take only observes the requested prefix or suffix. Read suffix
// blocks backwards but emit the surviving elements in their original
// order. If there are too few, the original take reports its own error.
template <class T>
std::vector<T> compact(Filter<T> code, const T* threshold, const std::vector<T>& input, P amount) {
    const size_t n = input.size();
    const auto [limit, tail] = take_limit(amount, n);
    std::vector<T> out;
    if (!limit)
        return out;
    if (n <= block && limit == n) {
        out.resize(n);
        out.resize(code(threshold, input.data(), out.data(), n));
        return out;
    }
    // A sparse result grows with the number selected. A dense first
    // block can reserve the full span without zeroing unfilled cells.
    constexpr size_t batch = 2048;
    alignas(64) T scratch[batch];
    for (size_t i = 0; i < n && out.size() < limit; i += batch) {
        const size_t size = std::min(batch, n - i);
        const auto pos = tail ? n - i - size : i;
        const auto kept = code(threshold, input.data() + pos, scratch, size);
        if (kept > size)
            throw std::logic_error("filter returned an invalid size");
        const auto take = std::min(kept, limit - out.size());
        if (!i && (kept >= size / 2 || limit <= batch))
            out.reserve(limit);
        if (tail) {
            for (size_t j = 0; j < take; ++j)
                out.push_back(scratch[kept - 1 - j]);
        } else
            out.insert(out.end(), scratch, scratch + take);
    }
    if (tail)
        std::reverse(out.begin(), out.end());
    return out;
}

template <class T, Kind K, Use use>
P filter(P limit, P data, Filter<T> code, Site site, P bound = nullptr, V* writable = nullptr,
         P amount = nullptr) {
    return result(site, [&] {
        if (limit->kind != K || data->kind != K || !limit->scalar() || data->shape.size() != 1)
            throw std::logic_error("inconsistent filter arguments");
        if (bound && (bound->kind != K || !bound->scalar()))
            throw std::logic_error("inconsistent second threshold");
        if (data->form || limit->form || (bound && bound->form)) {
            if constexpr (use == Use::values)
                return form(K, Shape{{data->shape[0].name, unknown, {}}});
            else
                return form(use == Use::sum || use == Use::tree ? K
                            : use == Use::count                 ? Kind::integer
                                                                : Kind::flag);
        }
        const auto& input = data->get<std::vector<T>>();
        const T threshold[]{limit->get<std::vector<T>>()[0], bound ? bound->get<std::vector<T>>()[0] : T(0)};
        if constexpr (use == Use::any || use == Use::all) {
            // The producer has no callbacks or failure cases. Once one
            // block determines the answer, later blocks are unobservable.
            for (size_t i = 0; i < input.size(); i += block) {
                const auto n = std::min(block, input.size() - i);
                auto hits = code(threshold, input.data() + i, nullptr, n);
                if (use == Use::any ? hits != 0 : hits != n)
                    return flag(use == Use::any);
            }
            return flag(use == Use::all);
        } else if constexpr (use == Use::odd) {
            if (input.empty())
                return identity(Math::lxor, Kind::flag);
            return flag(count_matches(code, threshold, input) % 2 != 0);
        } else if constexpr (use == Use::count) {
            return natural(count_matches(code, threshold, input));
        } else if constexpr (use == Use::sum) {
            return stored(K, std::vector<T>{ordered(code, threshold, input, site)});
        } else if constexpr (use == Use::tree) {
            return stored(K, std::vector<T>{pairwise(code, threshold, input)});
        } else {
            // Generated kernels read the whole current pack before
            // writing it. The output cursor never passes unread input.
            if (writable && writable->payload.use_count() == 1) {
                auto& cells = writable->write<std::vector<T>>();
                const auto n = code(threshold, cells.data(), cells.data(), cells.size());
                if (n > cells.size())
                    throw std::logic_error("filter returned an invalid size");
                cells.resize(n);
                writable->shape = Shape{{data->shape[0].name, n, {}}};
                return *writable;
            }
            auto output = compact(code, threshold, input, amount);
            Shape shape{{data->shape[0].name, output.size(), {}}};
            return stored(K, std::move(output), std::move(shape));
        }
    });
}
} // namespace
#define FILTER_ENTRY(name, consumer, element, kind)                                                          \
    HAP_ENTRY P hp_##name##_##kind(P a, P b, Filter<element> code, Site site) {                             \
        return filter<element, Kind::kind, Use::consumer>(a, b, code, site);                                 \
    }
FILTER_ENTRY(dense_filter, values, int32_t, i32)
FILTER_ENTRY(dense_filter, values, float, f32)
FILTER_ENTRY(dense_filter, values, double, f64)
FILTER_ENTRY(dense_count, count, int32_t, i32)
FILTER_ENTRY(dense_count, count, float, f32)
FILTER_ENTRY(dense_count, count, double, f64)
FILTER_ENTRY(selected_sum, sum, int32_t, i32)
FILTER_ENTRY(selected_sum, sum, float, f32)
FILTER_ENTRY(selected_tree, tree, float, f32)
FILTER_ENTRY(selected_tree, tree, double, f64)
FILTER_ENTRY(selected_sum, sum, double, f64)
#define SUMMARY(element, kind)                                                                               \
    FILTER_ENTRY(mask_any, any, element, kind)                                                               \
    FILTER_ENTRY(mask_all, all, element, kind)                                                               \
    FILTER_ENTRY(mask_odd, odd, element, kind)
SUMMARY(float, f32)
SUMMARY(double, f64)
SUMMARY(int32_t, i32)
#undef SUMMARY
#undef FILTER_ENTRY

#define BOUNDS(name, consumer, element, kind)                                                                \
    HAP_ENTRY P hp_bounds_##name##_##kind(P a, P b, Filter<element> code, Site site, P c) {                 \
        return filter<element, Kind::kind, Use::consumer>(a, b, code, site, c);                              \
    }
#define BOUNDS_TYPE(element, kind)                                                                           \
    BOUNDS(filter, values, element, kind)                                                                    \
    BOUNDS(count, count, element, kind)                                                                      \
    BOUNDS(any, any, element, kind)                                                                          \
    BOUNDS(all, all, element, kind)                                                                          \
    BOUNDS(odd, odd, element, kind)
BOUNDS_TYPE(float, f32)
BOUNDS_TYPE(double, f64)
BOUNDS_TYPE(int32_t, i32)
BOUNDS(sum, sum, int32_t, i32)
BOUNDS(sum, sum, float, f32)
BOUNDS(tree, tree, float, f32)
BOUNDS(tree, tree, double, f64)
BOUNDS(sum, sum, double, f64)
#undef BOUNDS_TYPE
#undef BOUNDS

#define COMPACT(element, kind)                                                                               \
    HAP_ENTRY P hp_reuse_filter_##kind(P a, V* b, Filter<element> code, Site s) {                           \
        return filter<element, Kind::kind, Use::values>(a, b, code, s, nullptr, b);                          \
    }                                                                                                        \
    HAP_ENTRY P hp_bounds_reuse_##kind(P a, V* b, Filter<element> code, Site s, P c) {                      \
        return filter<element, Kind::kind, Use::values>(a, b, code, s, c, b);                                \
    }                                                                                                        \
    HAP_ENTRY P hp_slice_filter_##kind(P a, P b, Filter<element> code, Site s, P n) {                       \
        return filter<element, Kind::kind, Use::values>(a, b, code, s, nullptr, nullptr, n);                 \
    }
COMPACT(int32_t, i32)
COMPACT(float, f32)
COMPACT(double, f64)
#undef COMPACT
} // namespace hap::rt

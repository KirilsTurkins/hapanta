#include "core/matches.hpp"

#include <cstring>

namespace hap::rt {
namespace {
using namespace selection;
enum class Output { indices, values, count, sum };

// The private mask ABI returns bit i for item i. Addressing stays at
// full precision because the block origin is added outside the kernel.
template <class T> struct Matches {
    Filter<T> code;
    const std::vector<T>& keys;
    T threshold[2];

    size_t mask(size_t i, size_t n) const {
        return code(threshold, keys.data() + i, nullptr, n);
    }
    size_t size() const {
        return keys.size();
    }
};

template <class T, Kind K, Output use>
P matches(P limit, P keys, Filter<T> code, Site site, P bound = nullptr, P amount = nullptr,
          P column = nullptr) {
    return result(site, [&]() -> V {
        if (keys->kind != K || keys->shape.size() != 1 || limit->kind != K || !limit->scalar() ||
            (bound && (bound->kind != K || !bound->scalar())))
            throw std::logic_error("inconsistent selection keys");
        if constexpr (use != Output::indices) {
            if (!column || column->shape.size() != 1)
                throw std::logic_error("missing selection column");
            mask_axis(keys->shape, column->shape[0]);
        }
        if (keys->form || limit->form || (bound && bound->form)) {
            if constexpr (use == Output::indices)
                return form(Kind::integer, vector_shape(unknown));
            else if constexpr (use == Output::count)
                return form(Kind::integer);
            else if constexpr (use == Output::sum)
                return form(column->kind);
            else
                return form(column->kind, Shape{{column->shape[0].name, unknown, {}}});
        }
        Matches<T> m{code,
                     keys->get<std::vector<T>>(),
                     {limit->get<std::vector<T>>()[0], bound ? bound->get<std::vector<T>>()[0] : T(0)}};
        if constexpr (use == Output::indices)
            return indices(m, amount);
        else if constexpr (use == Output::count)
            return natural(count_matches(code, m.threshold, m.keys));
        else {
            constexpr bool sum = use == Output::sum;
            if (column->form) {
                if constexpr (sum)
                    return form(column->kind);
                else {
                    size_t n = 0;
                    for (size_t i = 0; i < m.keys.size(); i += 64)
                        n += std::popcount(m.mask(i, std::min<size_t>(64, m.keys.size() - i)));
                    return form(column->kind, Shape{{column->shape[0].name, n, {}}});
                }
            }
            if constexpr (sum)
                site += std::strlen(site) + 1;
            switch (column->kind) {
            case Kind::i32:
                return gather<int32_t, sum>(m, *column, site);
            case Kind::f32:
                return gather<float, sum>(m, *column, site);
            case Kind::f64:
                return gather<double, sum>(m, *column, site);
            default:
                throw std::logic_error("unsupported selection column");
            }
        }
    });
}
} // namespace
#define PICK(name, use, element, kind)                                                                       \
    HAP_ENTRY P hp_pick_##name##_##kind(P a, P b, Filter<element> code, Site site, P column) {              \
        return matches<element, Kind::kind, Output::use>(a, b, code, site, nullptr, nullptr, column);        \
    }
#define MATCHES(element, kind)                                                                               \
    HAP_ENTRY P hp_indices_##kind(P a, P b, Filter<element> code, Site site) {                              \
        return matches<element, Kind::kind, Output::indices>(a, b, code, site);                              \
    }                                                                                                        \
    HAP_ENTRY P hp_bounds_indices_##kind(P a, P b, Filter<element> code, Site site, P bound) {              \
        return matches<element, Kind::kind, Output::indices>(a, b, code, site, bound);                       \
    }                                                                                                        \
    HAP_ENTRY P hp_slice_indices_##kind(P a, P b, Filter<element> code, Site site, P amount) {              \
        return matches<element, Kind::kind, Output::indices>(a, b, code, site, nullptr, amount);             \
    }                                                                                                        \
    PICK(filter, values, element, kind)                                                                      \
    PICK(sum, sum, element, kind)                                                                            \
    PICK(count, count, element, kind)
MATCHES(float, f32)
MATCHES(double, f64)
MATCHES(int32_t, i32)
#undef MATCHES
#undef PICK
} // namespace hap::rt

#include "core/value.hpp"

namespace hap::rt {
namespace {
template <class T> using Extreme = uint64_t (HAPANTA_CALL *)(const T*, const T*, T*, size_t);

// The status distinguishes an empty reduction from every floating answer,
// including either infinity. A form does not evaluate the reduction.
template <class T, Kind K, bool uniform> P extreme_fold(P a, P b, Extreme<T> code, Site site) {
    return result(site, [&] {
        if (!b || b->kind != K || b->shape.size() != 1 || (uniform && !a) ||
            (a && (a->kind != K || a->scalar() != uniform)))
            throw std::logic_error("inconsistent extreme arguments");
        if (a)
            (void)agree(a->shape, b->shape);
        if (b->form || (a && a->form))
            return form(K);
        const auto& data = b->get<std::vector<T>>();
        const T* left = a ? a->get<std::vector<T>>().data() : nullptr;
        T value{};
        if (code(left, data.data(), &value, data.size()))
            throw std::domain_error("empty fold has no identity");
        return stored(K, std::vector<T>{value});
    });
}
} // namespace
#define EXTREME_ENTRY(name, type, kind, broadcast)                                                           \
    HAP_ENTRY P hp_dense_extreme_##name(P a, P b, Extreme<type> code, Site site) {                          \
        return extreme_fold<type, Kind::kind, broadcast>(a, b, code, site);                                  \
    }
EXTREME_ENTRY(f32, float, f32, false)
EXTREME_ENTRY(f64, double, f64, false)
EXTREME_ENTRY(uniform_f32, float, f32, true)
EXTREME_ENTRY(uniform_f64, double, f64, true)
#undef EXTREME_ENTRY
} // namespace hap::rt

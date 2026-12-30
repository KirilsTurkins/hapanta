#include "core/value.hpp"
#include "core/work.hpp"

namespace hap::rt {
namespace {
template <class T> using Rows = void (HAPANTA_CALL *)(const T*, const T*, T*, const size_t*);

// Flatten only the axes on the same side of the selected dimension.
// Each leading cell is independent. A trailing cell becomes one row
// with contiguous lanes. The kernel always owns the full ordered axis.
template <class T, Kind K, bool scan, bool broadcast, bool rows = false, bool weighted = false>
P axis(P a, P b, Rows<T> apply, Site site, const char* label) {
    return result(site, [&] {
        if (!b || b->kind != K || (broadcast && !a) || (a && (a->kind != K || a->scalar() != broadcast)))
            throw std::logic_error("inconsistent axis operands");
        auto input = a ? agree(a->shape, b->shape) : b->shape;
        const auto i = axis_index(input, label);
        auto output = input;
        if constexpr (!scan)
            output.erase(output.begin() + static_cast<ptrdiff_t>(i));
        if (b->form || (a && a->form))
            return form(K, output);
        if constexpr (weighted) {
            if (!a || a->shape.size() != 1 || a->shape[0] != input.back())
                throw std::logic_error("inconsistent row weights");
        }
        if (input != b->shape || (a && !broadcast && !weighted && input != a->shape))
            throw std::logic_error("unexpected axis broadcasting");
        auto out = allocate(form(K), output);
        if (!out.size() || !b->size())
            return out; // value-initialized +0 identity
        const size_t dims[]{input[i].length, strides(input)[i]};
        const auto right = b->get<std::vector<T>>().data();
        auto dest = out.write<std::vector<T>>().data();
        if constexpr (rows) {
            if (i + 1 != input.size())
                throw std::logic_error("expected final-axis row sum");
            const auto left = a ? a->get<std::vector<T>>().data() : nullptr;
            const auto grain = 1 + ((1u << 20) - 1) / dims[0];
            work::split(out.size(), grain, 64 / sizeof(T),
                        [=](size_t row, size_t count) noexcept -> uint64_t {
                            const size_t shape[]{count, dims[0]};
                            apply(left && !weighted ? left + row * dims[0] : left, right + row * dims[0],
                                  dest + row, shape);
                            return 0;
                        });
        } else {
            const auto cell = dims[0] * dims[1];
            const auto left = a ? a->get<std::vector<T>>().data() : nullptr;
            for (size_t start = 0, n = b->size(); start < n; start += cell) {
                apply(left && !broadcast ? left + start : left, right + start, dest, dims);
                dest += scan ? cell : dims[1];
            }
        }
        return out;
    });
}
} // namespace
#define AXIS_ENTRY(op, type, kind, scan)                                                                     \
    HAP_ENTRY P hp_dense_axis_##op##_##kind(P a, P b, Rows<type> code, Site site, const char* label) {      \
        return axis<type, Kind::kind, scan, false>(a, b, code, site, label);                                 \
    }                                                                                                        \
    HAP_ENTRY P hp_dense_axis_##op##_uniform_##kind(P a, P b, Rows<type> code, Site site,                   \
                                                     const char* label) {                                    \
        return axis<type, Kind::kind, scan, true>(a, b, code, site, label);                                  \
    }
AXIS_ENTRY(sum, float, f32, false)
AXIS_ENTRY(sum, double, f64, false)
AXIS_ENTRY(scan, float, f32, true)
AXIS_ENTRY(scan, double, f64, true)
#undef AXIS_ENTRY

HAP_ENTRY P hp_dense_axis_rows_f32(P a, P b, Rows<float> code, Site site, const char* label) {
    return axis<float, Kind::f32, false, false, true>(a, b, code, site, label);
}
HAP_ENTRY P hp_dense_axis_rows_f64(P a, P b, Rows<double> code, Site site, const char* label) {
    return axis<double, Kind::f64, false, false, true>(a, b, code, site, label);
}
HAP_ENTRY P hp_dense_axis_weighted_f32(P a, P b, Rows<float> code, Site site, const char* label) {
    return axis<float, Kind::f32, false, false, true, true>(a, b, code, site, label);
}
HAP_ENTRY P hp_dense_axis_weighted_f64(P a, P b, Rows<double> code, Site site, const char* label) {
    return axis<double, Kind::f64, false, false, true, true>(a, b, code, site, label);
}
} // namespace hap::rt

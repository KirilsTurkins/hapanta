#include "core/project_tile.hpp"
#include "core/work.hpp"

#include <algorithm>
#include <type_traits>

namespace hap::rt {
namespace {
template <class T, bool rows = false>
using MapFn = std::conditional_t<rows, void (HAPANTA_CALL *)(const T*, const T*, T*, size_t),
                                 void (HAPANTA_CALL *)(const T*, const T*, T*, size_t, size_t)>;
template <class T> using ThreeFn = void (HAPANTA_CALL *)(const T*, const T*, T*, size_t, const T*);

template <class T, Kind K, bool rows, unsigned uniform, class Code>
P projected(P a, P b, Code code, Site site,
            std::conditional_t<std::is_same_v<Code, ThreeFn<T>>, ThreeFn<T>, MapFn<T>> compact, P c = nullptr,
            V* slot = nullptr) {
    constexpr bool triple = std::is_same_v<Code, ThreeFn<T>>;
    return at(site, [&]() -> P {
        if (!a || !b || a->kind != K || b->kind != K || (triple && (!c || c->kind != K)))
            throw std::logic_error("inconsistent projected operands");
        const auto& frame = b->shape;
        if (frame.size() < 2)
            throw std::logic_error("missing named axes");
        if (a->form || b->form || (c && c->form)) {
            auto shape = agree(a->shape, frame);
            if constexpr (triple)
                shape = agree(shape, c->shape);
            if constexpr (rows)
                shape.pop_back();
            return keep(form(K, std::move(shape)));
        }
        if (a->shape.size() > frame.size() || (c && c->shape.size() > frame.size()))
            throw std::logic_error("expected a full projected frame");
        check_agreement(a->shape, frame);
        if constexpr (triple)
            check_agreement(c->shape, frame);
        Shape reduced;
        if constexpr (rows)
            reduced.assign(frame.begin(), frame.end() - 1);
        auto* out = destination(K, rows ? reduced : frame, slot);
        if (!b->size())
            return out; // empty sum has identity +0
        const Projection l(a, frame), r(c ? c : b, frame);
        if (l.fixed != (uniform >= 1) || r.fixed != (uniform == 2))
            throw std::logic_error("inconsistent named-axis projection");
        const auto span = rows ? frame.back().length : common_span(frame, l, r);
        const auto* x = a->get<std::vector<T>>().data();
        const auto* y = b->get<std::vector<T>>().data();
        const auto* z = c ? c->get<std::vector<T>>().data() : nullptr;
        auto* dst = out->write<std::vector<T>>().data();
        // A one-item fold preserves its only element, including -0.
        // Longer folds still need an independent accumulator per row.
        if (compact && projection::candidate(span, sizeof(T), rows) &&
            tile::map<T, triple>(a, b, c, l, r, x, y, z, dst, compact, span))
            return out;
        // Keep each reduction whole. A pointwise map can also split
        // inside a long run, with offsets computed from the global index.
        const auto unit = rows ? span : size_t{1};
        const auto grain = 1 + ((1u << 20) - 1) / unit;
        work::split(b->size() / unit, grain, 64 / sizeof(T),
                    [=, &frame, &l, &r](size_t start, size_t n) noexcept -> uint64_t {
                        const auto end = (start + n) * unit;
                        for (size_t i = start * unit; i < end;) {
                            const auto length = rows ? span : std::min(span - i % span, end - i);
                            const auto left = x + l.index(i, frame);
                            if constexpr (triple)
                                code(left, y + i, dst + i / unit, length, z + r.index(i, frame));
                            else if constexpr (rows)
                                code(left, y + i, dst + i / unit, length);
                            else
                                code(left, y + i, dst + i, length, length);
                            i += length;
                        }
                        return 0;
                    });
        return out;
    });
}
} // namespace

#define PROJECT(op, name, type, kind, rows, uniform)                                                         \
    HAP_ENTRY P hp_dense_project_##op##_##name(P a, P b, MapFn<type, rows> code, Site site,                 \
                                                MapFn<type> compact) {                                       \
        return projected<type, Kind::kind, rows, uniform>(a, b, code, site, compact);                        \
    }
#define TRIPLE(op, name, type, kind, rows, uniform)                                                          \
    HAP_ENTRY P hp_dense_project_three_##op##_##name(P a, P b, ThreeFn<type> code, Site site, P c,          \
                                                      ThreeFn<type> compact) {                               \
        return projected<type, Kind::kind, rows, uniform>(a, b, code, site, compact, c);                     \
    }
#define SPANS(op, type, kind, rows)                                                                          \
    PROJECT(op, kind, type, kind, rows, 0)                                                                   \
    PROJECT(op, uniform_##kind, type, kind, rows, 1)                                                         \
    TRIPLE(op, kind, type, kind, rows, 0)                                                                    \
    TRIPLE(op, uniform_##kind, type, kind, rows, 1)                                                          \
    TRIPLE(op, two_scalars_##kind, type, kind, rows, 2)
SPANS(map, float, f32, false)
SPANS(map, double, f64, false)
SPANS(rows, float, f32, true)
SPANS(rows, double, f64, true)
#undef SPANS
#undef TRIPLE
#undef PROJECT

#define PROJECT(name, type, kind, uniform)                                                                   \
    HAP_ENTRY P hp_reuse_project_map_##name(P a, V* b, MapFn<type> code, Site site, MapFn<type> compact) {  \
        return projected<type, Kind::kind, false, uniform>(a, b, code, site, compact, nullptr, b);           \
    }
#define TRIPLE(name, type, kind, uniform)                                                                    \
    HAP_ENTRY P hp_reuse_project_three_map_##name(P a, V* b, ThreeFn<type> code, Site site, P c,            \
                                                   ThreeFn<type> compact) {                                  \
        return projected<type, Kind::kind, false, uniform>(a, b, code, site, compact, c, b);                 \
    }
#define REUSE(type, kind)                                                                                    \
    PROJECT(kind, type, kind, 0)                                                                             \
    PROJECT(uniform_##kind, type, kind, 1)                                                                   \
    TRIPLE(kind, type, kind, 0)                                                                              \
    TRIPLE(uniform_##kind, type, kind, 1)                                                                    \
    TRIPLE(two_scalars_##kind, type, kind, 2)
REUSE(float, f32)
REUSE(double, f64)
#undef REUSE
#undef TRIPLE
#undef PROJECT
} // namespace hap::rt

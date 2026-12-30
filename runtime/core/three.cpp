#include "core/value.hpp"
#include "core/tree.hpp"

namespace hap::rt {
HAP_ENTRY P hp_frame_guard(P a, P b, P, Site site) {
    return at(site, [&]() -> P {
        check_agreement(a->shape, b->shape);
        return nullptr;
    });
}
namespace {
template <class T> using Kernel = void (HAPANTA_CALL *)(const T*, const T*, T*, size_t, const T*);

// The ordinary dense ABI plus one final read-only source. Compile-time
// scalar operands have a fixed address in every worker. For a reduction
// the destination has one element. Only +/₂ has independent subtrees.
template <class T, Kind K, bool sum, unsigned scalars, bool tree = false>
P three(P a, P b, Kernel<T> code, Site site, P c, V* slot = nullptr) {
    return at(site, [&]() -> P {
        if (!a || !b || !c || a->kind != K || b->kind != K || c->kind != K || a->scalar() != (scalars >= 1) ||
            b->scalar() || c->scalar() != (scalars == 2))
            throw std::logic_error("inconsistent three-input kernel");
        // The middle source occupies the fifth argument. Compare in
        // source order even when the first argument is a scalar.
        const auto& frame = b->shape;
        if constexpr (sum)
            if (frame.size() != 1)
                throw std::logic_error("expected a vector reduction");
        if (a->form || b->form || c->form) {
            auto shape = agree(agree(a->shape, c->shape), frame);
            if constexpr (sum)
                shape.clear();
            return keep(form(K, std::move(shape)));
        }
        if constexpr (scalars < 2) {
            if ((scalars == 0 && frame != a->shape) || frame != c->shape) {
                (void)agree(agree(a->shape, c->shape), frame);
                throw std::logic_error("inconsistent three-input shapes");
            }
        }
        const Shape scalar;
        auto* out = destination(K, sum ? scalar : frame, slot);
        const auto x = a->get<std::vector<T>>().data();
        const auto y = b->get<std::vector<T>>().data();
        const auto z = c->get<std::vector<T>>().data();
        auto dst = out->write<std::vector<T>>().data();
        const auto n = b->size();
        if constexpr (tree) {
            loops::tree(dst, n, [=](size_t i, size_t count, T* d) noexcept {
                code(scalars || !i ? x : x + i, i ? y + i : y, d, count, scalars == 2 || !i ? z : z + i);
            });
        } else if constexpr (sum)
            code(x, y, dst, n, z);
        else if (n < (4u << 20) / sizeof(T))
            code(x, y, dst, n, z);
        else
            work::split(n, (1u << 20) / sizeof(T), 64 / sizeof(T),
                        [=](size_t i, size_t count) noexcept -> uint64_t {
                            code(scalars ? x : x + i, y + i, dst + i, count, scalars == 2 ? z : z + i);
                            return 0;
                        });
        return out;
    });
}
} // namespace
#define THREE_ENTRY(name, type, kind, count)                                                                 \
    HAP_ENTRY P hp_reuse_three_map_##name(P a, V* b, Kernel<type> code, Site site, P c) {                   \
        return three<type, Kind::kind, false, count>(a, b, code, site, c, b);                                \
    }                                                                                                        \
    HAP_ENTRY P hp_dense_three_map_##name(P a, P b, Kernel<type> code, Site site, P c) {                    \
        return three<type, Kind::kind, false, count>(a, b, code, site, c);                                   \
    }                                                                                                        \
    HAP_ENTRY P hp_dense_three_sum_##name(P a, P b, Kernel<type> code, Site site, P c) {                    \
        return three<type, Kind::kind, true, count>(a, b, code, site, c);                                    \
    }                                                                                                        \
    HAP_ENTRY P hp_dense_three_tree_##name(P a, P b, Kernel<type> code, Site site, P c) {                   \
        return three<type, Kind::kind, true, count, true>(a, b, code, site, c);                              \
    }
THREE_ENTRY(f32, float, f32, 0)
THREE_ENTRY(f64, double, f64, 0)
THREE_ENTRY(uniform_f32, float, f32, 1)
THREE_ENTRY(uniform_f64, double, f64, 1)
THREE_ENTRY(two_scalars_f32, float, f32, 2)
THREE_ENTRY(two_scalars_f64, double, f64, 2)
#undef THREE_ENTRY
#define LAST_ENTRY(name, type, kind, count)                                                                  \
    HAP_ENTRY P hp_reuse_three_last_map_##name(P a, P b, Kernel<type> code, Site site, V* c) {              \
        return three<type, Kind::kind, false, count>(a, b, code, site, c, c);                                \
    }
#define FIRST_ENTRY(kind, type)                                                                              \
    HAP_ENTRY P hp_reuse_three_left_map_##kind(V* a, P b, Kernel<type> code, Site site, P c) {              \
        return three<type, Kind::kind, false, 0>(a, b, code, site, c, a);                                    \
    }                                                                                                        \
    LAST_ENTRY(kind, type, kind, 0)                                                                          \
    LAST_ENTRY(uniform_##kind, type, kind, 1)
FIRST_ENTRY(f32, float)
FIRST_ENTRY(f64, double)
#undef FIRST_ENTRY
#undef LAST_ENTRY
} // namespace hap::rt

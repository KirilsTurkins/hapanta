#include "core/algorithm.hpp"
#include "core/reduction.hpp"
#include "array/array.hpp"

#include <bit>

namespace hap::rt {
namespace {
// The compiler proves element type and rank before replacing an SSA region.
// Recheck the storage contract at the boundary, including the actual run-time
// extents of arrays that were read from a file, console or other request.
template <Kind K, Family F, bool broadcast = false>
P region(P a, P b, Map code, Site site, V* writable = nullptr) {
    return at(site, [&]() -> P {
        if (!b || b->kind != K || (a && a->kind != K) || b->scalar() || (broadcast && !a) ||
            (a && a->scalar() != broadcast))
            throw std::logic_error("inconsistent native array arguments");
        if constexpr (F == Family::matrix) {
            if (!a)
                throw std::logic_error("missing left contraction argument");
            return keep(contract(*a, *b, site, std::bit_cast<Matrix>(code)));
        } else {
            const auto& frame = b->shape;
            if constexpr (F == Family::sum || F == Family::tree)
                if (frame.size() != 1)
                    throw std::logic_error("expected a vector reduction");
            Rule rule;
            rule.kernel = code;
            rule.family = F;
            rule.broadcast = broadcast;
            if (a && !broadcast && a->shape != frame) {
                auto merged = agree(a->shape, frame);
                if (a->form || b->form)
                    return keep(run_kernel(rule, a, b, merged, site));
                throw std::logic_error("unexpected broadcasting at dense boundary");
            }
            // Last SSA use is necessary, but records, views or requests
            // may still share storage. Never write into a borrowed input.
            if constexpr (F == Family::map)
                if (writable && !b->form && (!a || !a->form) && writable->writable() &&
                    writable->shape == frame) {
                    if (auto n = b->size())
                        execute_kernel(rule, a, b, *writable, n, site);
                    return writable;
                }
            return keep(run_kernel(rule, a, b, frame, site));
        }
    });
}
} // namespace
#define DENSE_ENTRY(operation, type)                                                                         \
    HAP_ENTRY P hp_dense_##operation##_##type(P a, P b, Map code, Site site) {                              \
        return region<Kind::type, Family::operation>(a, b, code, site);                                      \
    }
DENSE_ENTRY(map, i32)
DENSE_ENTRY(map, f32)
DENSE_ENTRY(map, f64)
DENSE_ENTRY(sum, f32)
DENSE_ENTRY(sum, f64)
DENSE_ENTRY(tree, f32)
DENSE_ENTRY(tree, f64)
DENSE_ENTRY(matrix, f32)
DENSE_ENTRY(matrix, f64)
#undef DENSE_ENTRY

#define REUSE_ENTRY(type)                                                                                    \
    HAP_ENTRY P hp_reuse_left_map_##type(V* a, P b, Map code, Site site) {                                  \
        return region<Kind::type, Family::map>(a, b, code, site, a);                                         \
    }                                                                                                        \
    HAP_ENTRY P hp_reuse_both_map_##type(V* a, V* b, Map code, Site site) {                                 \
        return region<Kind::type, Family::map>(a, b, code, site, b->writable() ? b : a);                     \
    }                                                                                                        \
    HAP_ENTRY P hp_reuse_map_##type(P a, V* b, Map code, Site site) {                                       \
        return region<Kind::type, Family::map>(a, b, code, site, b);                                         \
    }
REUSE_ENTRY(i32)
REUSE_ENTRY(f32)
REUSE_ENTRY(f64)
#undef REUSE_ENTRY

HAP_ENTRY P hp_dense_map_uniform_i32(P a, P b, Map code, Site site) {
    return region<Kind::i32, Family::map, true>(a, b, code, site);
}
HAP_ENTRY P hp_reuse_map_uniform_i32(P a, V* b, Map code, Site site) {
    return region<Kind::i32, Family::map, true>(a, b, code, site, b);
}
#define UNIFORM_ENTRY(type)                                                                                  \
    HAP_ENTRY P hp_dense_map_uniform_##type(P a, P b, Map code, Site site) {                                \
        return region<Kind::type, Family::map, true>(a, b, code, site);                                      \
    }                                                                                                        \
    HAP_ENTRY P hp_reuse_map_uniform_##type(P a, V* b, Map code, Site site) {                               \
        return region<Kind::type, Family::map, true>(a, b, code, site, b);                                   \
    }                                                                                                        \
    HAP_ENTRY P hp_dense_sum_uniform_##type(P a, P b, Map code, Site site) {                                \
        return region<Kind::type, Family::sum, true>(a, b, code, site);                                      \
    }                                                                                                        \
    HAP_ENTRY P hp_dense_tree_uniform_##type(P a, P b, Map code, Site site) {                               \
        return region<Kind::type, Family::tree, true>(a, b, code, site);                                     \
    }
UNIFORM_ENTRY(f32)
UNIFORM_ENTRY(f64)
#undef UNIFORM_ENTRY
namespace {
P checked_fold(P input, Checked code, bool scan, Site site, Checked bounded = nullptr) {
    return result(site, [&] {
        if (input->kind != Kind::i32 || input->shape.size() != 1)
            throw std::logic_error("inconsistent checked reduction arguments");
        const auto shape = scan ? input->shape : Shape{};
        if (input->form)
            return form(Kind::i32, shape);
        auto out = allocate(form(Kind::i32), shape);
        const auto dst = out.write<Ints>().data();
        if (bounded && input->size() >= 32 && reduce_i32(bounded, *input, dst, input->size()))
            return out;
        auto error = code(nullptr, elements<int32_t>(*input).data(), dst, input->size());
        if (error)
            fault(site, "i32 overflow", static_cast<size_t>(error >> 16));
        return out;
    });
}
} // namespace
HAP_ENTRY P hp_dense_checked_sum_i32(P, P input, Checked code, Site site) {
    return checked_fold(input, code, false, site);
}
HAP_ENTRY P hp_dense_bounded_sum_i32(P, P input, Checked code, Site site, Checked bounded) {
    return checked_fold(input, code, false, site, bounded);
}
HAP_ENTRY P hp_dense_checked_scan_i32(P, P input, Checked code, Site site) {
    return checked_fold(input, code, true, site);
}
} // namespace hap::rt

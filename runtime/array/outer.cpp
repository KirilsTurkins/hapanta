#include "array/keys.hpp"
#include "core/work.hpp"

#include <algorithm>
#include <string_view>

namespace hap::rt {
namespace {
Shape table_shape(const V& a, const V& b) {
    if (a.kind != b.kind || a.shape.size() != 1 || b.shape.size() != 1)
        throw std::logic_error("inconsistent outer product arguments");
    return append(a.shape, b.shape);
}

template <Kind K, class T> P generated(P a, P b, PartitionMap map, Matrix sum, Site site) {
    return result(site, [&] {
        auto axes = table_shape(*a, *b);
        if (a->kind != K)
            throw std::logic_error("inconsistent outer product type");
        if (sum)
            axes = b->shape;
        if (a->form || b->form)
            return form(K, std::move(axes));
        const auto m = a->size(), n = b->size();
        auto out = allocate(form(K), axes);
        if (!m || !n)
            return out;
        const auto* x = a->get<std::vector<T>>().data();
        const auto* y = b->get<std::vector<T>>().data();
        auto* dst = out.write<std::vector<T>>().data();
        if (sum) {
            // The complete reduction of each column belongs to one worker.
            // Avoid splitting very narrow output bands across threads.
            const auto grain = std::max<size_t>(64, 1 + ((1u << 21) - 1) / m);
            work::split(n, grain, 64 / sizeof(T), [=](size_t first, size_t count) noexcept -> uint64_t {
                const size_t dims[]{m, count};
                sum(x, y + first, dst + first, dims);
                return 0;
            });
        } else {
            const auto grain = 1 + ((1u << 20) / sizeof(T) - 1) / n;
            work::split(m, grain, 1, [=](size_t first, size_t count) noexcept -> uint64_t {
                for (auto i = first; i < first + count; ++i)
                    map(x + i, y, dst + i * n, n, n);
                return 0;
            });
        }
        return out;
    });
}

V distribute(const V& a, const V& b, std::string_view op, Site site) {
    table_shape(a, b);
    if (a.kind != Kind::integer)
        throw std::logic_error("expected exact integers");
    if (a.form || b.form)
        return form(Kind::integer, b.shape);
    Numbers dst(b.size());
    if (!dst.empty() && a.size()) {
        const auto reduced = reduce(Reduction::fold, Math::add, nullptr, a, "", site);
        const auto& total = reduced.get<Numbers>()[0].n;
        const auto length = Integer::natural(a.size());
        const auto& y = b.get<Numbers>();
        for (size_t i = 0; i < y.size(); ++i) {
            if (op == "mul")
                dst[i] = Exact(total * y[i].n);
            else {
                const auto term = length * y[i].n;
                dst[i] = Exact(op == "add" ? total + term : op == "sub" ? total - term : term - total);
            }
        }
    }
    return stored(Kind::integer, std::move(dst), b.shape);
}

V quantified(const V& a, const V& b, std::string_view op) {
    table_shape(a, b);
    if (a.form || b.form)
        return form(Kind::flag, b.shape);
    const auto test = op.substr(3);
    const bool all = op.starts_with("all"), odd = op.starts_with("odd");
    const auto m = a.size(), n = b.size();
    auto constant = [&](bool flag) {
        return stored(Kind::flag, Flags(n, static_cast<uint8_t>(flag)), b.shape);
    };
    if (!m || !n)
        return constant(all);
    if (test == "eq" || test == "ne") {
        const bool different = test == "ne";
        if (odd || all == different) {
            // not-equal parity is the complement of equality parity only
            // when the number of tested items is odd.
            return membership(a, b, true, odd, different && (!odd || (m & 1)));
        }
        // All equal, or its negation. Include the first element in the
        // equality check because NaN does not equal itself.
        for (size_t i = 0; i < m; ++i)
            if (compare_at(a, 0, a, i) != 0)
                return constant(different);
        Flags flags(n);
        for (size_t i = 0; i < n; ++i)
            flags[i] = (compare_at(a, 0, b, i) == 0) != different;
        return stored(Kind::flag, std::move(flags), b.shape);
    }
    const bool less = test == "lt" || test == "le";
    const bool inclusive = test == "le" || test == "ge";
    const bool smallest = less != all;
    size_t best = unknown;
    for (size_t i = 0; i < m; ++i) {
        const auto cmp = compare_at(a, i, a, best == unknown ? i : best);
        if (cmp == 2) {
            if (all)
                return constant(false);
            continue;
        }
        if (best == unknown || (smallest ? cmp < 0 : cmp > 0))
            best = i;
    }
    if (best == unknown)
        return constant(false);
    Flags flags(n);
    for (size_t i = 0; i < n; ++i) {
        auto c = compare_at(a, best, b, i);
        flags[i] = c != 2 && ((less ? c < 0 : c > 0) || (inclusive && !c));
    }
    return stored(Kind::flag, std::move(flags), b.shape);
}
} // namespace

HAP_ENTRY P hp_exact_outer_sum(P a, P b, const char* op, Site s) {
    return result(s, [&] { return distribute(*a, *b, op, s); });
}
HAP_ENTRY P hp_quantified(P a, P b, const char* op, Site s) {
    return result(s, [&] { return quantified(*a, *b, op); });
}
#define OUTER(type, kind)                                                                                    \
    HAP_ENTRY P hp_outer_map_##kind(P a, P b, PartitionMap k, Site s) {                                     \
        return generated<Kind::kind, type>(a, b, k, nullptr, s);                                             \
    }                                                                                                        \
    HAP_ENTRY P hp_outer_sum_##kind(P a, P b, Matrix k, Site s) {                                           \
        return generated<Kind::kind, type>(a, b, nullptr, k, s);                                             \
    }
OUTER(float, f32)
OUTER(double, f64)
#undef OUTER
} // namespace hap::rt

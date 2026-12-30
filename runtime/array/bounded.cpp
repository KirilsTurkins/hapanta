#include "array/array.hpp"
#include "core/loops.hpp"
#include "common/contraction.hpp"

namespace hap::rt {
namespace {
uint32_t magnitude(int32_t x) {
    return x < 0 ? 0u - uint32_t(x) : uint32_t(x);
}
uint32_t maximum(const Ints& values) {
    uint32_t limit = 0;
    for (auto v : values)
        limit = std::max(limit, magnitude(v));
    return limit;
}
bool narrow(const Numbers& values, int32_t* packed, uint32_t& limit) {
    for (const auto& v : values) {
        int64_t small;
        if (!v.n.small_operand(small))
            return false;
        *packed = static_cast<int32_t>(small);
        limit = std::max(limit, magnitude(*packed++));
    }
    return true;
}
bool bounded(uint32_t x, uint32_t y, size_t k) {
    // Triangle inequality holds for every prefix, not just the answer.
    // The full expression x*y*k could overflow even a uint64_t.
    return uint64_t(x) * y <= uint64_t(INT32_MAX) / k;
}

V integer_matrix(const V& a, const V& b, Matrix code, Site site) {
    auto shape = contraction(a.shape, b.shape);
    const auto k = a.shape.back().length;
    if (a.form || b.form || !k || a.kind != b.kind || !volume(shape))
        return contract(a, b, site);
    const size_t m = a.size() / k, n = b.size() / k;
    if (n < contraction_plan::columns || m < contraction_plan::rows)
        return contract(a, b, site);
    if (a.kind == Kind::i32) {
        const auto& x = a.get<Ints>();
        const auto& y = b.get<Ints>();
        if (bounded(maximum(x), maximum(y), k)) {
            Ints dst(m * n);
            loops::matrix(code, x.data(), y.data(), dst.data(), m, k, n);
            return stored(Kind::i32, std::move(dst), std::move(shape));
        }
    } else if (a.kind == Kind::integer && k >= contraction_plan::exact_terms) {
        // Exact operands need conversion. Decline rather than making
        // success depend on the availability of temporary storage.
        std::unique_ptr<int32_t[]> x(new (std::nothrow) int32_t[m * k]);
        std::unique_ptr<int32_t[]> y(new (std::nothrow) int32_t[k * n]);
        uint32_t ax = 0, by = 0;
        if (x && y && narrow(a.get<Numbers>(), x.get(), ax) && narrow(b.get<Numbers>(), y.get(), by) &&
            bounded(ax, by, k)) {
            std::unique_ptr<int32_t[]> dst(new (std::nothrow) int32_t[m * n]);
            if (dst) {
                loops::matrix(code, x.get(), y.get(), dst.get(), m, k, n);
                Numbers output;
                output.reserve(m * n);
                for (size_t i = 0; i < m * n; ++i)
                    output.emplace_back(dst[i]);
                return stored(Kind::integer, std::move(output), std::move(shape));
            }
        }
    }
    // A failed bound is inconclusive. The original loop decides the
    // value or the first product / prefix fault in row-major order.
    return contract(a, b, site);
}
} // namespace
HAP_ENTRY P hp_bounded_matrix(P a, P b, Matrix kernel, Site site) {
    return result(site, [&] { return integer_matrix(*a, *b, kernel, site); });
}
} // namespace hap::rt

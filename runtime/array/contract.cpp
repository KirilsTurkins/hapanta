#include "array/array.hpp"
#include "core/loops.hpp"

namespace hap::rt {
namespace {
template <class T> void dense(const V& a, const V& b, V& out, size_t m, size_t n, size_t k) {
    const auto& left = a.get<std::vector<T>>();
    const auto& right = b.get<std::vector<T>>();
    auto& answer = out.write<std::vector<T>>();
    for (size_t i = 0; i < m; ++i) {
        for (size_t j = 0; j < n; ++j) {
            T sum = left[i * k] * right[j];
            for (size_t t = 1; t < k; ++t) {
                T term = left[i * k + t] * right[t * n + j];
                sum = sum + term;
            }
            answer[i * n + j] = sum;
        }
    }
}
} // namespace
V contract(const V& a, const V& b, Site site, Matrix kernel) {
    auto shape = contraction(a.shape, b.shape);
    const auto k = a.shape.back().length;
    auto kind = result_kind(Math::mul, a.kind, b.kind);
    if (a.form || b.form)
        return form(kind, shape);
    auto out = allocate(form(kind), shape);
    if (!k || !out.size())
        return out;
    auto m = a.size() / k, n = b.size() / k;
    if (kernel && floating(kind)) {
        if (kind == Kind::f32)
            loops::matrix(kernel, a.get<Singles>().data(), b.get<Singles>().data(),
                          out.write<Singles>().data(), m, k, n);
        else
            loops::matrix(kernel, a.get<Doubles>().data(), b.get<Doubles>().data(),
                          out.write<Doubles>().data(), m, k, n);
    } else if (kind == Kind::f32)
        dense<float>(a, b, out, m, n, k);
    else if (kind == Kind::f64)
        dense<double>(a, b, out, m, n, k);
    else if (kind == Kind::integer) {
        const auto& x = a.get<Numbers>();
        const auto& y = b.get<Numbers>();
        auto& dst = out.write<Numbers>();
        for (size_t i = 0; i < m; ++i)
            for (size_t j = 0; j < n; ++j)
                dst[i * n + j] = Exact(integer_dot(x, y, i * k, j, 1, n, k));
    } else if (kind == Kind::i32) {
        const auto& x = a.get<Ints>();
        const auto& y = b.get<Ints>();
        auto& dst = out.write<Ints>();
        for (size_t i = 0; i < m; ++i)
            for (size_t j = 0; j < n; ++j) {
                int64_t total = 0;
                for (size_t t = 0; t < k; ++t) {
                    const auto term = int64_t(x[i * k + t]) * y[t * n + j];
                    if (term < INT32_MIN || term > INT32_MAX)
                        fault(site, "i32 overflow in product", t);
                    total += term;
                    if (total < INT32_MIN || total > INT32_MAX)
                        fault(site, "i32 overflow in sum", t);
                }
                dst[i * n + j] = static_cast<int32_t>(total);
            }
    } else if (exact(kind))
        dense<Exact>(a, b, out, m, n, k);
    else {
        for (size_t i = 0; i < m; ++i)
            for (size_t j = 0; j < n; ++j) {
                V sum;
                for (size_t t = 0; t < k; ++t) {
                    auto x = cell(a, i * k + t), y = cell(b, t * n + j);
                    auto term = math(Math::mul, &x, y, site);
                    sum = t ? math(Math::add, &sum, term, site) : term;
                }
                assign(out, i * n + j, sum);
            }
    }
    return out;
}
HAP_ENTRY P hp_contract(P a, P b, P, Site s) {
    return result(s, [&] { return contract(*a, *b, s); });
}
} // namespace hap::rt

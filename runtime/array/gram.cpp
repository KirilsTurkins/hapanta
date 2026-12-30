#include "array/array.hpp"
#include "core/gram.hpp"

namespace hap::rt {
namespace {
enum class Product { rows, columns, cross };

template <class T, Kind K, Product mode> P product(P x, P y, Matrix kernel, Site site) {
    return result(site, [&] {
        if (!x || !y || x->kind != K || y->kind != K || x->shape.size() != 2 || y->shape.size() != 2 ||
            (mode != Product::cross && x != y))
            throw std::logic_error("inconsistent product inputs");
        constexpr bool columns = mode == Product::columns;
        auto reversed = Shape(y->shape.rbegin(), y->shape.rend());
        auto shape = columns ? contraction(reversed, x->shape) : contraction(x->shape, reversed);
        if (x->form || y->form)
            return form(K, shape);
        auto out = allocate(form(K), shape);
        if (out.size() && x->size()) {
            const auto m = x->shape[columns ? 1 : 0].length;
            const auto k = x->shape[columns ? 0 : 1].length;
            const auto* left = x->get<std::vector<T>>().data();
            auto* dst = out.write<std::vector<T>>().data();
            if constexpr (columns)
                loops::column_gram(kernel, left, dst, m, k);
            else if constexpr (mode == Product::rows)
                loops::gram(kernel, left, dst, m, k);
            else
                loops::cross<false>(kernel, left, y->get<std::vector<T>>().data(), dst, m, k,
                                    y->shape[0].length);
        }
        return out;
    });
}
} // namespace

HAP_ENTRY P hp_dense_gram_f32(P a, P b, Matrix code, Site site) {
    return product<float, Kind::f32, Product::rows>(a, b, code, site);
}
HAP_ENTRY P hp_dense_gram_f64(P a, P b, Matrix code, Site site) {
    return product<double, Kind::f64, Product::rows>(a, b, code, site);
}
HAP_ENTRY P hp_dense_column_gram_f32(P a, P b, Matrix code, Site site) {
    return product<float, Kind::f32, Product::columns>(a, b, code, site);
}
HAP_ENTRY P hp_dense_column_gram_f64(P a, P b, Matrix code, Site site) {
    return product<double, Kind::f64, Product::columns>(a, b, code, site);
}
HAP_ENTRY P hp_dense_cross_f32(P a, P b, Matrix code, Site site) {
    return product<float, Kind::f32, Product::cross>(a, b, code, site);
}
HAP_ENTRY P hp_dense_cross_f64(P a, P b, Matrix code, Site site) {
    return product<double, Kind::f64, Product::cross>(a, b, code, site);
}
} // namespace hap::rt

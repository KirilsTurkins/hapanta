#include "array/array.hpp"
#include "array/exact_line.hpp"
#include "core/dyadic_sum.hpp"
#include "core/fixed.hpp"
#include "core/slice.hpp"

namespace hap::rt {
namespace {
template <class T> void totals(P left, const V& data, V& out, line::Code native) {
    auto x = left ? elements<T>(*left) : std::span<const T>{};
    auto y = elements<T>(data);
    auto& cells = out.write<std::vector<T>>();
    const auto length = data.shape.front().length;
    const auto columns = data.size() / length;
    for (size_t i = 0; i < cells.size(); ++i) {
        const auto start = (i / columns) * length;
        if (native && columns == 1) {
            auto line = left ? x.subspan(start, length) : std::span<const T>{};
            if (auto total = lines::attempt(line, y, native)) {
                cells[i] = *total;
                continue;
            }
        }
        auto at = i % columns;
        DyadicSum<T> sum;
        if (left) {
            for (size_t j = 0; j < length; ++j, at += columns)
                sum.product(x[start + j], y[at]);
        } else {
            for (size_t j = 0; j < length; ++j, at += columns)
                sum.add(y[at]);
        }
        cells[i] = sum.finish();
    }
}

// Signed integer progressions have exact first and second moments.
// The centered product formula uses a constant number of operations,
// even when the dot product cannot fit in a machine integer.
std::optional<V> linear_total(P left, const V& data) {
    auto y = progression(data);
    if (!y)
        return {};
    const auto length = y->count;
    auto ends = [=](Progression line) { return int64_t(line.first) + line.at(length - 1); };
    if (!left)
        return integer(ends(*y) * length / 2);
    auto x = progression(*left);
    if (!x || x->count != length)
        return {};
    const Integer n(length);
    const auto mean = Integer(3) * Integer(ends(*x)) * Integer(ends(*y));
    const auto covariance = (n * n - Integer(1)) * Integer(x->step) * Integer(y->step);
    auto [total, remainder] = divide(n * (mean + covariance), Integer(12));
    assert(remainder.zero());
    return stored(Kind::integer, Numbers{Exact(std::move(total))});
}

V rounded(P left, const V& data, Site site, line::Code native = nullptr) {
    (void)axis_index(data.shape, {});
    auto shape =
        left ? contraction(left->shape, data.shape) : Shape(data.shape.begin() + 1, data.shape.end());
    auto kind = result_kind(left ? Math::mul : Math::add, left ? left->kind : Kind::any, data.kind);
    // A fixed-width integer has no representation for infinity.
    // These observations return the complete mathematical integer.
    if (fixed(kind))
        kind = Kind::integer;
    if (data.form || (left && left->form))
        return form(kind, shape);
    if (exact(kind)) {
        if (auto value = linear_total(left, data))
            return std::move(*value);
        auto exact_data = [](const V& value) {
            return fixed(value.kind) ? widen_fixed(value) : materialize(value);
        };
        auto y = exact_data(data);
        if (left)
            return contract(exact_data(*left), y, site);
        return reduce(Reduction::fold, Math::add, nullptr, y, {}, site);
    }
    auto out = allocate(form(kind), shape);
    if (!data.shape.front().length || !out.size())
        return out;
    if (kind == Kind::f32)
        totals<float>(left, data, out, native);
    else if (kind == Kind::f64)
        totals<double>(left, data, out, native);
    else
        throw std::invalid_argument("expected numeric data");
    return out;
}
} // namespace

HAP_ENTRY P hp_certified_round(P left, P right, line::Code native, Site site) {
    return result(site, [&] { return rounded(left, *right, site, native); });
}
HAP_ENTRY P hp_single_round(P left, P right, P, Site site) {
    return result(site, [&] { return rounded(left, *right, site); });
}
} // namespace hap::rt

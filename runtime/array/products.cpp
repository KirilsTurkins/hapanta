#include "array/array.hpp"
#include "core/accumulator.hpp"

namespace hap::rt {
// The fast accumulator is exact while both factors fit in int32 and the
// sum fits in int64. Promote before any operation would be out of range.
namespace {
template <bool backward>
Integer dot(const Numbers& a, const Numbers& b, size_t x, size_t y, size_t dx, size_t dy, size_t n) {
    auto factor = [&]() -> const Integer& { return b[backward ? b.size() - 1 - y : y].n; };
    int64_t small = 0;
    size_t i = 0;
    for (; i < n; ++i, x += dx, y += dy) {
        int64_t left, right;
        if (!a[x].n.small_operand(left) || !factor().small_operand(right))
            break;
        const int64_t term = left * right;
        if ((term > 0 && small > INT64_MAX - term) || (term < 0 && small < INT64_MIN - term))
            break;
        small += term;
    }
    if (i == n)
        return Integer(small);
    ExactSum total(small);
    for (; i < n; ++i, x += dx, y += dy)
        total.product(a[x].n, factor());
    return total.finish();
}
V reverse_dot(const V& a, const V& b, Site axis, Site product) {
    if (a.kind != Kind::integer || b.kind != Kind::integer || a.shape.size() != 1 || b.shape.size() != 1)
        throw std::logic_error("expected integer vectors");
    if (product) {
        auto frame = at(product, [&] { return agree(a.shape, b.shape); });
        axis_index(frame, axis);
    } else
        contraction(a.shape, b.shape);
    if (a.form || b.form)
        return form(Kind::integer);
    const auto& left = a.get<Numbers>();
    const auto& right = b.get<Numbers>();
    const bool symmetric = &left == &right;
    const auto count = symmetric ? left.size() / 2 : left.size();
    auto total = dot<true>(left, right, 0, 0, 1, 1, count);
    if (symmetric) {
        // The middle cell of an odd vector contributes only once.
        total = total + total;
        if (left.size() % 2)
            total = total + left[count].n * left[count].n;
    }
    return stored(Kind::integer, Numbers{std::move(total)});
}

V sum_products(const V& a, const V& b, const char* axis, Site product) {
    if (a.kind != Kind::integer || b.kind != Kind::integer)
        throw std::invalid_argument("expected integer factors");
    auto shape = at(product, [&] { return agree(a.shape, b.shape); });
    const auto k = axis_index(shape, axis);
    const auto length = shape[k].length;
    auto xs = project(a.shape, shape);
    auto ys = project(b.shape, shape);
    const auto dx = xs[k], dy = ys[k];
    const auto index = static_cast<ptrdiff_t>(k);
    shape.erase(shape.begin() + index);
    xs.erase(xs.begin() + index);
    ys.erase(ys.begin() + index);
    if (a.form || b.form)
        return form(Kind::integer, std::move(shape));
    const auto& left = a.get<Numbers>();
    const auto& right = b.get<Numbers>();
    const auto n = volume(shape);
    Numbers results;
    results.reserve(n);
    for (size_t i = 0; i < n; ++i)
        results.emplace_back(
            integer_dot(left, right, offset(i, shape, xs), offset(i, shape, ys), dx, dy, length));
    return stored(Kind::integer, std::move(results), std::move(shape));
}
} // namespace
Integer integer_dot(const Numbers& a, const Numbers& b, size_t x, size_t y, size_t dx, size_t dy, size_t n) {
    return dot<false>(a, b, x, y, dx, dy, n);
}
HAP_ENTRY P hp_reverse_products(P a, P b, Site axis, Site fold, Site product) {
    return result(fold, [&] { return reverse_dot(*a, *b, axis, product); });
}
HAP_ENTRY P hp_reverse_contract(P a, P b, P, Site site) {
    return result(site, [&] { return reverse_dot(*a, *b, nullptr, nullptr); });
}
HAP_ENTRY P hp_sum_products(P a, P b, const char* axis, Site site) {
    return result(site, [&] { return sum_products(*a, *b, axis, site); });
}
HAP_ENTRY P hp_quotient_total(P a, P b, const char* axis, Site fold, Site division) {
    return result(fold, [&] {
        if (a->form || b->form || a->kind != Kind::integer || b->kind != Kind::integer || !b->scalar()) {
            auto values = at(division, [&] { return math(Math::div, a, *b, division); });
            return reduce(Reduction::fold, Math::add, nullptr, values, axis, fold);
        }
        // Division precedes axis validation in the original expression.
        // On an empty frame division is never executed, even for zero.
        const auto& divisor = b->get<Numbers>()[0].n;
        if (divisor.zero() && a->size())
            fault(division, "division by zero", 0);
        auto sums = reduce(Reduction::fold, Math::add, nullptr, *a, axis, fold);
        sums.kind = Kind::rational;
        if (!divisor.zero())
            for (auto& value : sums.write<Numbers>())
                value = Exact(std::move(value.n), divisor);
        return sums;
    });
}
HAP_ENTRY P hp_integer_products(P a, P b, const char* axis, Site fold, Site product) {
    return result(fold, [&] { return sum_products(*a, *b, axis, product); });
}
} // namespace hap::rt

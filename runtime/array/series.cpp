#include "array/array.hpp"
#include "common/polynomial.hpp"

#include <algorithm>
#include <array>

namespace hap::rt {
namespace {
// Newton's forward formula gives p(i) = Σ C(i,d) Δ^d p(0).
// Summing i=0..n-1 replaces C(i,d) by C(n,d+1). Every division in the
// binomial recurrence is exact, including for very large integer extents.
class Differences {
    std::array<Exact, series_limit + 1> coefficients;
    size_t size;

  public:
    explicit Differences(const Numbers& terms) : size(terms.size()) {
        if (size > coefficients.size())
            throw std::logic_error("invalid sample count");
        for (size_t j = 0; j < size; ++j)
            coefficients[j] = terms[j];
        for (size_t order = 1; order < size; ++order)
            for (size_t j = size; j-- > order;)
                coefficients[j] = coefficients[j] - coefficients[j - 1];
        while (size && coefficients[size - 1].n.zero())
            --size;
    }
    Exact evaluate(size_t n, bool sum) const {
        Exact total;
        Integer choose = sum ? Integer::natural(n) : Integer(1);
        for (size_t d = 0; d < size; ++d) {
            const size_t order = d + size_t(sum);
            if (order > n)
                break;
            if (d)
                choose = divide(choose * Integer::natural(n - order + 1), Integer::natural(order)).first;
            total = total + coefficients[d] * choose;
        }
        return total;
    }
};

// Sampling p(lo+i) or p(n-1-lo-i) preserves its degree. A short
// segment needs only its actual length, even after several slices.
P segment(P amount, P samples, P length, Site site, bool take, bool reverse) {
    return result(site, [&] {
        if (length->form || (amount && amount->form))
            return form(samples->kind, vector_shape(unknown));
        const auto n = count(*length);
        const auto [lo, hi] = amount ? slice_bounds(*amount, n, take) : std::pair<size_t, size_t>{0, n};
        const auto width = std::min(samples->size(), hi - lo);
        if (samples->form)
            return form(samples->kind, vector_shape(width));
        if (n <= samples->size() || (!reverse && lo + width <= samples->size()))
            return slice(*samples, 0, lo, lo + width, reverse);
        const Differences poly(samples->get<Numbers>());
        Numbers out;
        out.reserve(width);
        for (size_t j = lo; j < lo + width; ++j)
            out.push_back(poly.evaluate(reverse ? n - 1 - j : j, false));
        return stored(samples->kind, std::move(out), vector_shape(width));
    });
}
} // namespace
HAP_ENTRY P hp_sample_extent(P amount, P length, size_t take, Site site) {
    return result(site, [&] {
        if (length->form || amount->form)
            return form(Kind::integer);
        const auto [lo, hi] = slice_bounds(*amount, count(*length), take != 0);
        return natural(hi - lo);
    });
}
HAP_ENTRY P hp_sample_reverse(P, P samples, P length, Site site) {
    return segment(nullptr, samples, length, site, false, true);
}
HAP_ENTRY P hp_sample_take(P amount, P samples, P length, Site site) {
    return segment(amount, samples, length, site, true, false);
}
HAP_ENTRY P hp_sample_drop(P amount, P samples, P length, Site site) {
    return segment(amount, samples, length, site, false, false);
}
HAP_ENTRY P hp_sample_take_reversed(P amount, P samples, P length, Site site) {
    return segment(amount, samples, length, site, true, true);
}
HAP_ENTRY P hp_sample_drop_reversed(P amount, P samples, P length, Site site) {
    return segment(amount, samples, length, site, false, true);
}
HAP_ENTRY P hp_sample_range(size_t width, P length, P, Site site) {
    return result(site, [&] {
        if (length->form)
            return form(Kind::integer, vector_shape(unknown));
        const auto n = std::min(width, count(*length));
        Numbers terms;
        terms.reserve(n);
        for (size_t j = 0; j < n; ++j)
            terms.emplace_back(Integer::natural(j));
        return stored(Kind::integer, std::move(terms), vector_shape(n));
    });
}
HAP_ENTRY P hp_sample_sum(P seed, P samples, P length, Site site) {
    return result(site, [&] {
        const auto kind = reduction_kind(Math::add, seed, *samples);
        if (samples->form || (seed && seed->form))
            return form(kind);
        const auto n = count(*length);
        if (n <= samples->size())
            return reduce(Reduction::fold, Math::add, seed, *samples, "", site);
        auto total = Differences(samples->get<Numbers>()).evaluate(n, true);
        if (seed)
            total = seed->get<Numbers>()[0] + total;
        return stored(kind, Numbers{std::move(total)});
    });
}
HAP_ENTRY P hp_sample_select(P samples, P key, P length, Site site) {
    return result(site, [&] {
        const auto n = length->form ? unknown : count(*length);
        const V frame{samples->kind, vector_shape(n), samples->form, {}};
        auto selection = positions(frame, *key, "");
        if (samples->form || key->form)
            return form(samples->kind, selection.shape);
        const auto& terms = samples->get<Numbers>();
        const Differences poly(terms);
        Numbers output;
        output.reserve(selection.positions.size());
        for (auto i : selection.positions)
            output.emplace_back(i < terms.size() ? terms[i] : poly.evaluate(i, false));
        return stored(samples->kind, std::move(output), std::move(selection.shape));
    });
}
} // namespace hap::rt

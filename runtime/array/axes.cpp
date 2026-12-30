#include "array/axes.hpp"
#include "common/names.hpp"
#include "text/utf8.hpp"

#include <algorithm>
#include <cstring>
#include <numeric>

namespace hap::rt {
namespace {
bool axis_name(std::string_view s) {
    if (s.empty())
        return false;
    for (size_t i = 0; i < s.size();) {
        const bool first = i == 0;
        const auto rune = static_cast<char32_t>(scalar_at(s, i));
        if (!names::letter(rune) && (first || !names::digit(rune)))
            return false;
    }
    return true;
}
V labels(const Shape& shape) {
    Strings names;
    if (named(shape))
        for (auto& axis : shape)
            names.push_back(axis.name);
    auto result = vector_shape(names.size());
    return stored(Kind::text, std::move(names), std::move(result));
}
V renamed(const V& names, const V& x) {
    if (names.form || names.shape.size() != 1 || named(names.shape) ||
        (names.kind != Kind::text && (names.kind != Kind::any || names.size())))
        throw std::invalid_argument("expected a positional vector of axis names");
    auto out = x;
    if (!names.size()) {
        for (auto& axis : out.shape)
            axis.name.clear();
        return out;
    }
    if (names.size() != out.shape.size())
        throw std::invalid_argument("expected one name per axis");
    for (size_t i = 0; i < names.size(); ++i) {
        const auto& name = names.get<Strings>()[i];
        if (!axis_name(name))
            throw std::invalid_argument("invalid axis name");
        out.shape[i].name = name;
    }
    validate(out.shape);
    return out;
}
std::vector<size_t> order(P ranks, size_t rank) {
    std::vector<size_t> axes(rank);
    if (!ranks) {
        std::iota(axes.rbegin(), axes.rend(), 0);
        return axes;
    }
    if (ranks->form || ranks->shape.size() != 1 || named(ranks->shape) || ranks->size() != rank ||
        (rank && ranks->kind != Kind::integer))
        throw std::invalid_argument("expected a positional vector of axis ordinals, one per axis");
    std::vector<bool> used(rank);
    for (size_t i = 0; i < rank; ++i) {
        const auto axis = ranks->get<Numbers>()[i].n.unsigned64();
        if (axis >= rank || used[axis])
            throw std::invalid_argument("expected distinct existing axes");
        used[axis] = true;
        axes[i] = axis;
    }
    return axes;
}
V permuted_view(P ranks, P x) {
    const auto axes = order(ranks, x->shape.size());
    auto view = *x;
    for (size_t i = 0; i < axes.size(); ++i)
        view.shape[i] = x->shape[axes[i]];
    return view;
}
} // namespace

HAP_ENTRY P hp_axes(P, P x, P, Site site) {
    return result(site, [&] { return labels(x->shape); });
}
HAP_ENTRY P hp_rename_axes(P names, P x, P, Site site) {
    return result(site, [&] { return renamed(*names, *x); });
}
HAP_ENTRY P hp_permute(P ranks, P x, P, Site site) {
    return result(site, [&] { return permute(*x, order(ranks, x->shape.size())); });
}

// Only the order is applied to metadata. A malformed input still faults
// at the original ⍉, even when the caller ignores the array contents.
HAP_ENTRY P hp_shape(P, P, P, Site);
HAP_ENTRY P hp_length(P, P, P, Site);
HAP_ENTRY P hp_permuted_shape(P ranks, P x, Site prior, Site site) {
    auto view = at(prior, [&] { return permuted_view(ranks, x); });
    return hp_shape(nullptr, &view, nullptr, site);
}
HAP_ENTRY P hp_permuted_length(P ranks, P x, Site prior, Site site) {
    auto view = at(prior, [&] { return permuted_view(ranks, x); });
    return hp_length(nullptr, &view, nullptr, site);
}
HAP_ENTRY P hp_permuted_axes(P ranks, P x, Site prior, Site site) {
    auto view = at(prior, [&] { return permuted_view(ranks, x); });
    return hp_axes(nullptr, &view, nullptr, site);
}

HAP_ENTRY P hp_permute_twice(P inner, P x, P outer, Site sites) {
    auto first = at(sites, [&] { return order(inner, x->shape.size()); });
    return result(sites + std::strlen(sites) + 1, [&] {
        auto second = order(outer, first.size());
        for (auto& axis : second)
            axis = first[axis];
        return permute(*x, second);
    });
}
} // namespace hap::rt

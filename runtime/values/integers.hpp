#pragma once

#include "values/space.hpp"

namespace hap::rt::transient {
// Numeric words from an element-wise map, a gather or a literal have
// the same order as the original exact integers. Keep short collections
// in that representation while a following selection or grade runs.
inline std::span<const Word> small_integers(Word value, Space& space) {
    if (auto items = object(value, Layout::integers); items && items->size <= 64)
        return {static_cast<const Word*>(items->data), items->size};
    auto data = handle(value);
    if (!data || data->kind != Kind::integer || data->form || data->shape.size() != 1 || named(data->shape) ||
        !data->shape.front().variable.empty() || !data->payload || data->size() > 64)
        return {};
    auto numbers = data->payload->get_if<Numbers>();
    if (!numbers || numbers->size() != data->size())
        return {};
    auto first = space.take<Word>(std::max<size_t>(1, numbers->size()));
    if (!first)
        return {};
    for (size_t i = 0; i < numbers->size(); ++i) {
        int64_t n;
        if (!(*numbers)[i].n.fits_signed(n) || !(first[i] = number_word(n)))
            return {};
    }
    return {first, numbers->size()};
}
} // namespace hap::rt::transient

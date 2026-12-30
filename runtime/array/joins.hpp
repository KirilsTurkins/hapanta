#pragma once

#include "core/value.hpp"
#include <cstring>

namespace hap::rt {
// A missing payload requests the original ordered or pairwise reduction.
V join_sequence(P seed, const V& data, const V& options, std::string_view plan);

// Both calling conventions can reserve the exact output once. Only
// copy after checking the type and size of every input, including
// empty fragments. The input views remain immutable across both passes.
template <class View, class Reserve>
bool join_byte_parts(size_t n, std::string_view separator, size_t limit, View view, Reserve reserve) {
    if (!n || (!separator.empty() && n - 1 > limit / separator.size()))
        return false;
    auto total = (n - 1) * separator.size();
    for (size_t i = 0; i < n; ++i) {
        std::string_view part;
        if (!view(i, part) || part.size() > limit - total)
            return false;
        total += part.size();
    }
    auto out = reserve(total);
    if (!total)
        return true;
    if (!out)
        return false;
    auto append = [&](std::string_view part) {
        if (!part.empty()) {
            std::memcpy(out, part.data(), part.size());
            out += part.size();
        }
    };
    for (size_t i = 0; i < n; ++i) {
        if (i)
            append(separator);
        std::string_view part;
        view(i, part);
        append(part);
    }
    return true;
}
} // namespace hap::rt

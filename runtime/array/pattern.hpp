#pragma once

#include "array/keys.hpp"
#include "core/slice.hpp"

#include <cstring>

namespace hap::rt::patterns {
inline void validate(const V& needle, const V& data, bool cut = false) {
    vector_keys(needle);
    vector_keys(data);
    like_keys(needle, data);
    if (needle.shape[0].name != data.shape[0].name)
        throw std::invalid_argument("search axis names differ");
    if (!needle.size())
        throw std::invalid_argument(cut ? "expected a nonempty pattern" : "empty search pattern");
}

// KMP retains a matching suffix for overlapping searches. A cut
// consumes the whole delimiter, so the next prefix starts at zero.
template <bool First, class Read, class Hit> void scan(size_t m, size_t n, Read read, bool overlap, Hit hit) {
    std::vector<size_t> prefix(m);
    auto advance = [&](size_t j, const auto& key) {
        while (j && key != read(true, j))
            j = prefix[j - 1];
        return j + (key == read(true, j));
    };
    for (size_t i = 1; i < m; ++i)
        prefix[i] = advance(prefix[i - 1], read(true, i));
    size_t j = 0;
    for (size_t i = 0; i < n; ++i) {
        j = advance(j, read(false, i));
        if (j == m) {
            hit(i + 1 - m);
            if constexpr (First)
                return;
            else
                j = overlap ? prefix[j - 1] : 0;
        }
    }
}

template <bool First, class Hit>
void byte_matches(std::string_view word, std::string_view bytes, bool overlap, Hit hit) {
    const auto m = word.size(), n = bytes.size();
    if (!m || m > n)
        return;
    if (m > 8) {
        scan<First>(m, n, [&](bool pattern, size_t i) { return (pattern ? word : bytes)[i]; }, overlap, hit);
        return;
    }
    // Search only complete candidate windows. Verification has
    // bounded cost even on a string of repeated first bytes.
    size_t i = 0;
    while (i <= n - m) {
        auto p = std::memchr(bytes.data() + i, static_cast<uint8_t>(word.front()), n - m - i + 1);
        if (!p)
            break;
        i = static_cast<size_t>(static_cast<const char*>(p) - bytes.data());
        if (m == 1 || !std::memcmp(p, word.data(), m)) {
            hit(i);
            if constexpr (First)
                return;
            else
                i += overlap ? 1 : m;
        } else
            ++i;
    }
}

template <bool First = false, class Hit> void starts(const V& needle, const V& data, bool overlap, Hit hit) {
    const auto m = needle.size(), n = data.size();
    if (m > n)
        return;
    if (needle.kind == Kind::u8) {
        byte_matches<First>(byte_view(needle), byte_view(data), overlap, hit);
        return;
    }
    V dense_pattern, dense_data;
    P a = &needle, b = &data;
    if (borrowed(needle)) {
        dense_pattern = materialize(needle);
        a = &dense_pattern;
    }
    if (borrowed(data)) {
        dense_data = materialize(data);
        b = &dense_data;
    }
    scan<First>(m, n, [&](bool pattern, size_t i) { return Key{pattern ? a : b, i}; }, overlap, hit);
}

template <class Emit> void segments(const V& needle, const V& data, Emit emit) {
    size_t first = 0;
    starts(needle, data, false, [&](size_t pos) {
        emit(first, pos);
        first = pos + needle.size();
    });
    emit(first, data.size());
}
} // namespace hap::rt::patterns

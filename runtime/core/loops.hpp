#pragma once

#include "core/panels.hpp"

#include <algorithm>

namespace hap::loops {
// Measurements on the first x64 target put the crossover between 2
// and 4 MiB of map output. Above that size aim for at least 1 MiB per
// worker. Matrix jobs instead amortize dispatch over 2M terms.
template <class Kernel, class T>
void map(Kernel kernel, const T* a, const T* b, T* out, size_t length, size_t extra = 0,
         bool broadcast = false) {
    if (length < (4u << 20) / sizeof(T)) {
        kernel(a, b, out, length + extra, length);
        return;
    }
    work::split(length, (1u << 20) / sizeof(T), 64 / sizeof(T), [=](size_t i, size_t n) noexcept -> uint64_t {
        kernel(a && !broadcast ? a + i : a, b + i, out + i, n + extra, length);
        return 0;
    });
}
template <class Kernel>
uint64_t checked(Kernel kernel, const int32_t* a, const int32_t* b, int32_t* out, size_t length,
                 bool broadcast = false) {
    if (length < (1u << 20))
        return kernel(a, b, out, length);
    return work::split(length, 1u << 18, 16, [=](size_t i, size_t n) noexcept -> uint64_t {
        auto code = kernel(a && !broadcast ? a + i : a, b + i, out + i, n);
        return code ? code + (uint64_t(i) << 16) : 0;
    });
}
template <class Kernel, class T>
void direct_matrix(Kernel kernel, const T* a, const T* b, T* out, size_t m, size_t k, size_t n) {
    // The full right matrix already exists, so k*n fits. Preserve
    // three-row panels and give every task the complete contraction axis.
    const auto per_task = std::max<size_t>(3, 1 + ((1u << 21) - 1) / (k * n));
    work::split(m, per_task, 3, [=](size_t start, size_t count) noexcept -> uint64_t {
        const size_t dims[]{count, k, n};
        kernel(a + start * k, b, out + start * n, dims);
        return 0;
    });
}

// Short rows and small working sets cost more to repack than to revisit.
// Require enough full bands to feed the same number of workers as a row
// split. Bound scratch for very long, skinny contractions.
template <class T> bool pack_matrix(size_t m, size_t k, size_t n) noexcept {
    if (m < 48 || k < 384 || n < 4 * panel_width<T> || k > 16384)
        return false;
    const auto bytes = work::l2_bytes();
    const auto budget = bytes ? bytes + bytes / 2 : 2u << 20;
    return k * n >= budget / sizeof(T) && n / panel_width<T> >= work::capacity();
}
template <class Kernel, class T>
void matrix(Kernel kernel, const T* a, const T* b, T* out, size_t m, size_t k, size_t n) {
    if (!m || !n || !k)
        return;
    if (pack_matrix<T>(m, k, n) && panels<false, false>(kernel, a, b, out, m, k, n))
        return;
    direct_matrix(kernel, a, b, out, m, k, n);
}
} // namespace hap::loops

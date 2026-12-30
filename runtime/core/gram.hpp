#pragma once

#include "core/loops.hpp"

namespace hap::loops {
// A +.× ⍉ B. With A=B only the lower block triangle is needed.
// Otherwise every row is paired with every row of B. Avoid a full
// transposed array when there is enough work per independent band.
template <bool Mirror, class Kernel, class T>
void cross(Kernel kernel, const T* a, const T* b, T* out, size_t m, size_t k, size_t n) {
    if (!m || !k || !n)
        return;
    if (n > panel_width<T> && (Mirror || n / panel_width<T> >= work::capacity() || m * n <= (1u << 21) / k) &&
        panels<true, Mirror>(kernel, a, b, out, m, k, n))
        return;
    auto right = std::make_unique_for_overwrite<T[]>(k * n);
    transpose(right.get(), b, n, k);
    matrix(kernel, a, right.get(), out, m, k, n);
}
template <class Kernel, class T> void gram(Kernel kernel, const T* x, T* out, size_t rows, size_t k) {
    cross<true>(kernel, x, x, out, rows, k, rows);
}

// (⍉ X) +.× X. Use the existing row-major X for the right panels.
// Transpose the left side once, then reuse it for every column band.
template <class Kernel, class T> void column_gram(Kernel kernel, const T* x, T* out, size_t rows, size_t k) {
    if (!rows || !k)
        return;
    auto left = std::make_unique_for_overwrite<T[]>(rows * k);
    transpose(left.get(), x, k, rows);
    // A small triangle offers less parallelism than the full rectangle.
    // Avoid losing workers to the short final bands at this crossover.
    if (rows > panel_width<T> &&
        (work::capacity() == 1 || rows * rows >= (size_t{1} << 22) * work::capacity() / k) &&
        panels<false, true>(kernel, left.get(), x, out, rows, k, rows))
        return;
    matrix(kernel, left.get(), x, out, rows, k, rows);
}
} // namespace hap::loops

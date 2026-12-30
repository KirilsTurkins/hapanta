#pragma once

#include <algorithm>
#include <cstddef>

namespace hap::loops {
// Transpose a row-major rectangle into disjoint storage.
template <class T> void transpose(T* dst, const T* src, size_t rows, size_t cols) {
    constexpr size_t side = sizeof(T) <= 8 ? 32 : 8;
    for (size_t r = 0; r < rows; r += side) {
        const auto end = std::min(rows, r + side);
        for (size_t c = 0; c < cols; c += side) {
            for (size_t j = c; j < std::min(cols, c + side); ++j) {
                for (size_t i = r; i < end; ++i)
                    dst[j * rows + i] = src[i * cols + j];
            }
        }
    }
}

} // namespace hap::loops

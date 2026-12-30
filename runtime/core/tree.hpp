#pragma once

#include "core/work.hpp"

#include <algorithm>
#include <array>
#include <bit>

namespace hap::loops {
// Only the explicit adjacent-pair tree may be split. A power-of-two
// tile is one complete subtree. At the ragged right edge the serial
// kernel already carries each odd term unchanged through missing levels.
// Repeating that rule over the roots reconstructs the original tree.
template <class T, class Run> void tree(T* out, size_t n, Run run) {
    constexpr size_t minimum = (1u << 20) / sizeof(T);
    if (n < 4 * minimum || work::capacity() < 2) {
        run(0, n, out);
        return;
    }
    const size_t goal = 4 * work::capacity();
    const size_t block = std::bit_ceil(std::max(minimum, 1 + (n - 1) / goal));
    const size_t count = 1 + (n - 1) / block;
    alignas(64) std::array<T, 4 * work::maximum> partial;
    work::split(count, 1, 1, [&](size_t first, size_t length) noexcept -> uint64_t {
        for (size_t j = first; j < first + length; ++j) {
            const size_t i = block * j;
            run(i, std::min(block, n - i), &partial[j]);
        }
        return 0;
    });
    for (size_t size = count; size > 1; size = (size + 1) / 2) {
        for (size_t i = 0; i < size / 2; ++i)
            partial[i] = partial[2 * i] + partial[2 * i + 1];
        if (size % 2)
            partial[size / 2] = partial[size - 1];
    }
    *out = partial[0];
}

template <class T, class Kernel>
void pairwise(Kernel code, const T* a, const T* b, T* out, size_t n, bool broadcast = false) {
    tree(out, n, [=](size_t i, size_t count, T* dst) noexcept {
        code(a && !broadcast && i ? a + i : a, i ? b + i : b, dst, count);
    });
}
} // namespace hap::loops

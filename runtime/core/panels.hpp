#pragma once

#include "core/transpose.hpp"
#include "core/work.hpp"

#include <atomic>
#include <memory>
#include <type_traits>

namespace hap::loops {
// Four 64-byte vectors across, whole three-row tiles down. A packed
// band is reused for every row of A. Keep the contraction unbroken so
// every output element has the same rounding as the direct kernel.
template <class T> inline constexpr size_t panel_width = 256 / sizeof(T);

template <bool Transpose, bool Mirror, class Kernel, class T>
bool panels(Kernel kernel, const T* a, const T* b, T* out, size_t m, size_t k, size_t n) {
    static_assert(std::is_floating_point_v<T> || (std::is_same_v<T, int32_t> && !Mirror && !Transpose));
    // Caller has already checked m*k, k*n and m*n. Mirror requires m=n.
    constexpr auto panel = panel_width<T>;
    constexpr size_t batch = 96;
    constexpr size_t pad = 64 / sizeof(T);
    static_assert(batch >= panel);
    const auto bands = 1 + (n - 1) / panel;
    const auto grain = 1 + ((1u << (Mirror ? 22 : 21)) - 1) / k;
    const auto available = std::min(bands, m * n / grain);
    const auto workers = available < 2 ? size_t{1} : std::min<size_t>(available, work::capacity());
    const auto limit = (SIZE_MAX / sizeof(T) - pad) / workers / panel;
    if (k > limit - batch)
        return false;
    const auto stride = panel * (k + batch);
    std::unique_ptr<T[]> scratch(new (std::nothrow) T[stride * workers + pad]);
    if (!scratch)
        return false;
    auto* workspace =
        reinterpret_cast<T*>((reinterpret_cast<uintptr_t>(scratch.get()) + 63) & ~uintptr_t{63});
    // Start with the tallest bands. Blocks owned by different tasks
    // cover disjoint pairs of output rectangles, including the mirror.
    std::atomic<size_t> next{};
    work::split(workers, 1, 1, [=, &next](size_t worker, size_t) noexcept -> uint64_t {
        auto* right = workspace + worker * stride;
        auto* block = right + panel * k;
        for (;;) {
            const auto part = next.fetch_add(1, std::memory_order_relaxed);
            if (part >= bands)
                break;
            const auto col = part * panel;
            const auto width = std::min(panel, n - col);
            if constexpr (Transpose)
                transpose(right, b + col * k, width, k);
            else
                for (size_t j = 0; j < k; ++j)
                    std::copy_n(b + j * n + col, width, right + j * width);
            for (size_t row = Mirror ? col : 0; row < m; row += batch) {
                const auto height = std::min(batch, m - row);
                const size_t dims[]{height, k, width};
                kernel(a + row * k, right, block, dims);
                for (size_t i = 0; i < height; ++i)
                    std::copy_n(block + i * width, width, out + (row + i) * n + col);
                if constexpr (Mirror) {
                    const auto skip = row == col ? width : size_t{0};
                    for (size_t j = 0; j < width; ++j) {
                        auto* dest = out + (col + j) * n + row;
                        for (size_t i = skip; i < height; ++i)
                            dest[i] = block[i * width + j];
                    }
                }
            }
        }
        return 0;
    });
    return true;
}
} // namespace hap::loops

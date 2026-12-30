#pragma once

#include "core/math.hpp"
#include "core/work.hpp"

#include <atomic>
#include <type_traits>

namespace hap::rt::selection {
template <class T> using Filter = size_t (HAPANTA_CALL *)(const T*, const T*, T*, size_t);

template <class T> size_t count_matches(Filter<T> code, const T* threshold, const T* data, size_t length) {
    if (!length)
        return 0;
    constexpr size_t grain = (1u << 20) / sizeof(T);
    if (length < 4 * grain || work::capacity() == 1)
        return code(threshold, data, nullptr, length);
    std::atomic<size_t> count{};
    work::split(length, grain, 64 / sizeof(T), [&](size_t base, size_t n) noexcept -> uint64_t {
        count.fetch_add(code(threshold, data + base, nullptr, n), std::memory_order_relaxed);
        return 0;
    });
    return count.load(std::memory_order_relaxed);
}

template <class T> size_t count_matches(Filter<T> code, const T* threshold, const std::vector<T>& input) {
    return count_matches(code, threshold, input.data(), input.size());
}

inline std::pair<size_t, bool> take_limit(P amount, size_t n) {
    if (amount && amount->kind == Kind::integer && amount->scalar() && !amount->form) {
        int64_t request;
        if (amount->get<Numbers>().front().n.fits_signed(request)) {
            const auto length = request < 0 ? size_t{0} - size_t(request) : size_t(request);
            if (length < n)
                return {length, request < 0};
        }
    }
    return {n, false};
}

template <class T> struct Ordered {
    T total{};
    size_t accepted = 0;
    void append(T item, Site site) {
        if constexpr (std::is_same_v<T, int32_t>) {
            const auto x = int64_t(total) + item;
            if (x < INT32_MIN || x > INT32_MAX)
                fault(site, "i32 overflow", accepted);
            total = static_cast<T>(x);
        } else
            total = accepted ? total + item : item;
        ++accepted;
    }
};
} // namespace hap::rt::selection

#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace hap::work {
inline constexpr unsigned maximum = 16;
// Work is restricted to disjoint, infallible native output regions or
// checked kernels returning a packed numeric error. No language callbacks,
// exceptions, global arena allocations or observable requests run here.
using Body = uint64_t (*)(const void*, size_t, size_t) noexcept;
unsigned capacity() noexcept;
size_t l2_bytes() noexcept;
uint64_t dispatch(size_t n, size_t grain, size_t multiple, Body fn, const void* context) noexcept;

template <class F> uint64_t split(size_t n, size_t grain, size_t multiple, const F& body) noexcept {
    static_assert(std::is_nothrow_invocable_r_v<uint64_t, const F&, size_t, size_t>);
    if (!grain || !multiple || n / grain < 2)
        return body(0, n);
    return dispatch(
        n, grain, multiple,
        [](const void* ctx, size_t start, size_t length) noexcept {
            return (*static_cast<const F*>(ctx))(start, length);
        },
        &body);
}
} // namespace hap::work

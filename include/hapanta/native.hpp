#pragma once

#include "abi.h"
#include "detail/fp.hpp"
#include "detail/probe.hpp"
#include "detail/receipt.hpp"

namespace hap::native {
// Check before any call that may use a wide ISA. Only the linked
// startup descriptor and the bounded launcher adapter call this helper.
namespace detail {

inline bool eligible(const uint8_t* spec, bool startup) {
    if (std::memcmp(spec, "HAP7", 4) || (spec[4] != 1 && spec[4] != 2) || spec[6] > 1 || spec[7] > 31)
        return false;
    const auto flags = spec[7];
    if ((!spec[6] && (flags & 15)) || ((flags & 4) && !(flags & 2)))
        return false;
    if (spec[5] != ((flags & 2) ? 16 : spec[6] ? 8 : 4))
        return false;
    uint64_t mask = 0;
    std::memcpy(&mask, spec + 8, 8);
    if (!mask || !receipt::verify(spec))
        return false;
    // The operator owns the CPU allocation of a managed service. Deployment
    // and rollback still run the full probe. No option or environment variable
    // on the target can change this policy.
    if (startup && spec[4] == 2)
        return true;
    const auto h = host::inspect();
    const auto caches = host::topology(h.mask);
    const uint32_t target[] = {host::feature_mask(h.features), caches.l1_data, caches.l2, caches.l3};
    return !std::memcmp(spec + 20, target, sizeof(target)) && mask == h.mask &&
           (!spec[6] || h.features.avx) && (!(flags & 1) || h.features.avx2) &&
           (!(flags & 2) || h.features.avx512f) && (!(flags & 4) || h.features.avx512vl) &&
           (!(flags & 8) || h.features.fma) && (!(flags & 16) || h.features.popcnt);
}

} // namespace detail
inline bool compatible() {
    return detail::eligible(hapanta_requirements(), true);
}

// The finalizer validates the exact stored contract without loading or running
// the candidate. A truncated receipt must never reach the native guard.
inline bool compatible(std::span<const uint8_t> descriptor) {
    if (descriptor.size() < receipt::header_size || descriptor.size() > receipt::header_size + receipt::limit)
        return false;
    uint32_t length{};
    std::memcpy(&length, descriptor.data() + 16, 4);
    return length == descriptor.size() - receipt::header_size && detail::eligible(descriptor.data(), false);
}

// Hold one instance per calling thread around a batch of kernel calls.
// The host application must keep its execution domain stable during use.
class Context {
    detail::FPControl previous;

  public:
    Context() : previous(detail::fp_control()) {
        if (!compatible())
            throw std::runtime_error("Execution domain changed. Rebuild on this machine.");
        detail::set_fp_control(detail::default_fp_control);
    }
    Context(const Context&) = delete;
    Context& operator=(const Context&) = delete;
    ~Context() {
        detail::set_fp_control(previous);
    }
};
} // namespace hap::native

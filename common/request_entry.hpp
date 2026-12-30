#pragma once

#include <cstdint>

namespace hap::rt::transient {
// A calculation cannot commit. Every successful exit of a transfer
// immediately returns its own final request. Neither kind can call
// through to user code in a guard or prefix.
enum class RequestEntry : uint8_t { general, calculation, transfer };
// A private descriptor begins with the entry kind and a forwarding
// arity (zero for ordinary transfers), followed by the performance site.
struct RequestPlan {
    static constexpr unsigned kind = 0, arity = 1, site = 2;
};
} // namespace hap::rt::transient

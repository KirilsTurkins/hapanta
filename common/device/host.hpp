#pragma once
#include <hapanta/detail/calling.h>

#include <cstddef>
#include <cstdint>

namespace hap::device {
// Dense sources advance by the destination byte offset. Scalar sources
// point to one repeated vector and use an all-zero offset mask.
struct HostInput {
    const void* data;
    size_t mask;
};
static_assert(sizeof(HostInput) == 16 && offsetof(HostInput, mask) == 8);
using HostEntry = void (HAPANTA_CALL *)(const HostInput*, void* output, size_t last_vector_offset);
inline constexpr size_t max_vector_bytes = 64;
} // namespace hap::device

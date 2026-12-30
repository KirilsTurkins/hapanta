#pragma once
#include "common/handle.hpp"
#include <cstddef>
#include <cstdint>

namespace hap::rt {
enum class ScalarEntry : uint8_t { loop, statistics, moments, columns };

// The first word is null for a signed exact integer, a private form
// marker for a checked i32, or a genuine handle for an arbitrary value.
// Only a null first word licenses the emitter's exact-integer operations.
struct IntegerSlot {
    P handle;
    int64_t value;

    static const V word32;
    static IntegerSlot i32(int32_t x) {
        return {&word32, x};
    }
    V field() const;
    P publish() const;
};
static_assert(offsetof(IntegerSlot, handle) == 0 && offsetof(IntegerSlot, value) == 8 &&
              sizeof(IntegerSlot) == 16);
} // namespace hap::rt

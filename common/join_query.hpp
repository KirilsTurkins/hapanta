#pragma once

#include <cstddef>
#include <cstdint>

namespace hap::rt::transient {
// The packed slot indices are followed by the consumer and the
// number of slots on its left. A unary consumer has no right slots.
enum class JoinQuery : uint8_t { count, utf8, empty, nonempty, same, different, equal, unequal };
// Encoded joins store one source kind for each slot, in a second
// array following the slot numbers. Text already contains UTF-8 bytes.
enum class SpanSource : uint8_t { bytes, text };
inline constexpr size_t join_slots = 16;
} // namespace hap::rt::transient

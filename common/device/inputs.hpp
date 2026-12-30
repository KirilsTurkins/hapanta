#pragma once

#include <cstdint>

namespace hap::device {
// A region with more than two free values passes them in a private
// record. The ordinary CPU body and the adapter use the same positions.
// Keys never depend on source identifiers or the HIR projection.
inline constexpr const char* input_keys[]{"a", "b", "c", "d", "e", "f", "g", "h"};
inline constexpr uint8_t max_inputs = sizeof(input_keys) / sizeof(*input_keys);
} // namespace hap::device

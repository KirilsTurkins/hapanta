#pragma once

#include "array/array.hpp"

namespace hap::rt {
// Each output position supplies one distinct source axis, checked by
// the caller even when the shape is empty or has unknown extents.
V permute(const V& data, const std::vector<size_t>& axes);
} // namespace hap::rt

#pragma once

#include "core/algorithm.hpp"

namespace hap::rt::edits {
// Only a single, total, scalar-to-scalar rule can replace a traversal.
// Checked kernels decline if they would have failed on any element.
const Rule* scalar_rule(const V& fn, Kind kind);
V prefix(const V& input, size_t count, ByteKernel bytes, Map numeric);
} // namespace hap::rt::edits

#pragma once

#include "core/value.hpp"

namespace hap::rt {
// Test whether a concrete value can be published in a plain data cell.
// The test never dereferences a cell, performs a request or runs a verb.
bool publication_data(const V& value);
} // namespace hap::rt

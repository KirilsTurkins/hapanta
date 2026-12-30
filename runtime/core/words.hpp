#pragma once

#include "core/algorithm.hpp"

namespace hap::rt {
// A missing payload requests the ordinary cell dispatcher. When failure
// is set, exactly one scalar call must replay the original checked fault.
V map_words(const WordMap&, P left, P right, size_t& failure);
} // namespace hap::rt

#pragma once
#include "ir/loop.hpp"

namespace hap::ir {
// Work slots whose entire observable prefix is initialized by the
// native body. The caller must also verify the ordinary loop contract.
uint32_t written_prefixes(const LoopPlan&);
} // namespace hap::ir

#pragma once
#include "common/integer_slot.hpp"
#include "core/algorithm.hpp"

namespace hap::rt {
bool statistics_method(uintptr_t address, Site wire, P left, P right, IntegerSlot& answer);
} // namespace hap::rt

#pragma once
#include "x64/generate.hpp"

namespace hap::x64 {
bool emit_moments(obj::Image&, const ir::Kernel&, Target, Report&);
} // namespace hap::x64

#pragma once

#include "x64/generate.hpp"
#include "x64/value_plan.hpp"

namespace hap::x64::value_code {
// Bind the per-program prefix validator to the consumers that still
// require a dynamic check after byte maps and views have been fused.
unsigned bind_utf8(Steps& steps, Target target);
void emit_utf8(obj::Image& image, Report& report);
} // namespace hap::x64::value_code

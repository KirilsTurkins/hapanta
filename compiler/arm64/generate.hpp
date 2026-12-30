#pragma once
#include "machine/generate.hpp"

namespace hap::arm64 {
using machine::Report;
using machine::Target;
void generate(obj::Image&, const ir::Program&, Target, Report&, device::Mode);
void requirements(obj::Image&);
bool supports(const ir::Program&);
bool supports_kernel(const ir::Kernel&);
void emit_function(obj::Image&, const ir::Function&);
void emit_kernel(obj::Image&, const ir::Kernel&, Target, Report&);
} // namespace hap::arm64

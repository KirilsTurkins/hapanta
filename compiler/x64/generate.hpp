#pragma once
#include "machine/generate.hpp"

namespace hap::x64 {
using machine::Report;
using machine::Target;
void generate(obj::Image&, const ir::Program&, Target, Report&, device::Mode);
void requirements(obj::Image&);
void emit_function(obj::Image&, const ir::Function&, bool optimize, Report&);
void emit_byte_map(obj::Image&, const ir::ByteMap&, Target, Report&);
void emit_recurrence(obj::Image&, const ir::Recurrence&, Target, Report&);
void emit_byte_digits(obj::Image&, const ir::ByteMap&, Target, Report&);
void emit_expansion(obj::Image&, const ir::ByteMap&, Target, Report&);
void emit_rows(obj::Image&, const ir::Kernel&, Target, Report&);
void emit_matrix(obj::Image&, const ir::Kernel&, Target, Report&);
void emit_filter(obj::Image&, const ir::Kernel&, Target, Report&);
void emit_byte_matches(obj::Image&, const ir::Kernel&, Target, Report&);
void emit_swap_bytes(obj::Image&, const ir::Kernel&, Target, Report&);
void emit_checked_fold(obj::Image&, const ir::Kernel&, Target, Report&);
void emit_integer(obj::Image&, const ir::Kernel&, Target, Report&);
void emit_kernel(obj::Image& image, const ir::Kernel& kernel, Target target, Report& report);
} // namespace hap::x64

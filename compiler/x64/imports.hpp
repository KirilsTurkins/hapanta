#pragma once

#include "ir/program.hpp"
#include "object/image.hpp"

namespace hap::x64 {
void emit_imports(obj::Image& image, const ir::Program& program);
} // namespace hap::x64

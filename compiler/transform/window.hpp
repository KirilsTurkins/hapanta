#pragma once

#include "hir/terms.hpp"
#include "ir/program.hpp"

namespace hap::transform {
void fixed_window(ir::Kernel&, unsigned width);
bool window_producer(const Stmt&);
} // namespace hap::transform

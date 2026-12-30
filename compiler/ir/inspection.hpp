#pragma once
#include "ir/program.hpp"
namespace hap::ir {
// Observe the verified equations before whole-program rewriting.
void inspect(std::ostream&, const Program&);
} // namespace hap::ir

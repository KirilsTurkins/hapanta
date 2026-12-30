#pragma once

#include "hir/program.hpp"
#include "syntax/unit.hpp"

namespace hap::workspace {
// Convert references once, while the resolver's identities are available.
// Source-only queries and kernels use the same detached equation model.
hir::Modules detach(std::vector<SourceUnit> input, bool application);
hir::Program bind(std::vector<SourceUnit> input);
} // namespace hap::workspace

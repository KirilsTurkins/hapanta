#pragma once

#include "hir/module.hpp"

#include <set>

namespace hap::sem {
// Pure admission has no machine, application launch, debug observer or
// optimization switches. The returned facts belong to this exact graph.
struct Resolution {
    hir::Bindings bindings;
    hir::Access access;
    std::set<std::string> providers;
};
Resolution resolve(const hir::Modules& units, uint32_t sites);
} // namespace hap::sem

#pragma once

#include "syntax/unit.hpp"
#include <set>

namespace hap::workspace {
// Ordinary source reads only. Qualified imports are resolved by the
// workspace, and are independent of lexical names inside this module.
std::set<std::string> module_reads(const Stmt& statement);
void prune_import(SourceUnit& unit, const std::set<std::string>& requested);
} // namespace hap::workspace

#pragma once

#include "ir/program.hpp"
#include "hir/terms.hpp"

#include <map>
#include <optional>

namespace hap::transform {
using Resolutions = std::map<const Expr*, const Stmt*>;
using Definitions = std::map<std::string, const Stmt*, std::less<>>;
std::optional<ir::Kernel> specialize(const Stmt& statement, const Definitions& visible, std::string symbol,
                                     bool external, bool optimize, const Resolutions* bindings = nullptr,
                                     std::string_view recovery_law = {});
std::optional<ir::Kernel> pointwise_lambda(const E& body, const std::string& type);
} // namespace hap::transform

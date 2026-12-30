#pragma once
#include "ir/program.hpp"
#include "hir/terms.hpp"

#include <optional>

namespace hap::transform {
Scalar scalar_parameter(const E& parameter, bool vector = false);
std::optional<ir::Recurrence> recurrence(const Stmt&, const ir::Function&, bool scan,
                                         const std::vector<ir::StateField>* fields = nullptr);
std::optional<ir::Recurrence> word_map(const Stmt&, const ir::Function&);
std::optional<ir::Recurrence> countdown(const Stmt&, const ir::Function&);
} // namespace hap::transform

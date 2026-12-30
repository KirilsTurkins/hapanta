#pragma once

#include "x64/value_plan.hpp"
#include "common/request_entry.hpp"

namespace hap::x64::value_code {
rt::transient::RequestEntry request_entry(const ir::Function&, const Steps&);
std::string request_plan(const ir::Function&, rt::transient::RequestEntry);
} // namespace hap::x64::value_code

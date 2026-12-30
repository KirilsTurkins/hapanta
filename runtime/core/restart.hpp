#pragma once

#include "core/value.hpp"

namespace hap::rt {
// Only a local argument of the running tail loop may be moved. The
// original caller, enclosing loops and other frames retain their values.
V* restart_argument(P input) noexcept;
struct GrowingIndex;
std::shared_ptr<GrowingIndex>* restart_index(P input) noexcept;
V* release_index_prefix(P input) noexcept;
} // namespace hap::rt

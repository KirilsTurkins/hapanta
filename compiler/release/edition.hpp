#pragma once

#include "release/graph.hpp"

namespace hap::release {
// The authority is compiled into both products from the toolchain's
// standard workspace. Neither API accepts a path to an edition catalog.
const hir::Authority& edition();
const artifact::Digest& edition_id();
} // namespace hap::release

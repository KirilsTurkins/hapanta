#pragma once

#include "hir/program.hpp"

namespace hap::hir::detail {
// Internal entry for the trusted workspace bridge. Never accept a decoded
// file here. The release reader goes through admit().
class Binder {
  public:
    static Program checked(Modules modules);
};
} // namespace hap::hir::detail

#pragma once

#include "hir/program.hpp"

namespace hap::release {
// Kept by the publisher. There is deliberately no source map field in a
// release, an installation request or the native support archive.
struct Location {
    Span where;
    std::string name;
};
using SourceMap = std::vector<Location>;
hir::Program project(const hir::Program& source, const hir::Authority& authority, SourceMap* map = nullptr);
} // namespace hap::release

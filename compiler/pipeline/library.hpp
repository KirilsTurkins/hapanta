#pragma once

#include "pipeline/compile.hpp"
#include "semantics/frontend.hpp"
#include "syntax/unit.hpp"
#include "workspace/archive.hpp"

namespace hap::pipeline {
void check_sources(std::vector<SourceUnit> sources, const Input&, bool optimize, sem::Root);
// An aggregate check needs no source archive.
void check_library(workspace::BuildSession&, const workspace::manifest::Package&,
                   const std::filesystem::path& standard, bool optimize);
// Check each exposed module as an import, retaining just the source files
// and dependency edges needed to compile them in another workspace.
workspace::dist::Archive library(workspace::BuildSession&, const workspace::manifest::Package&,
                                 const std::filesystem::path& standard, bool optimize);
workspace::dist::Archive library(const std::filesystem::path& directory,
                                 const std::filesystem::path& standard, bool optimize = true);
} // namespace hap::pipeline

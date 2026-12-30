#pragma once

#include "syntax/unit.hpp"
#include "workspace/snapshot.hpp"

#include <map>
#include <set>

namespace hap::workspace {
class BuildSession;
std::set<std::string> used_standard(const std::vector<SourceUnit>& units);
struct StandardHelper {
    unsigned line;
    std::set<std::string> callers;
};
std::map<std::string, StandardHelper> standard_helpers(const std::filesystem::path&);
struct StandardBinding {
    bool direct = false;
    std::set<std::string> calls;
};
std::map<std::string, StandardBinding> standard_bindings(const std::filesystem::path&,
                                                         const std::set<std::string>& names);
// Build-time edition authentication includes the complete, unpruned
// definition and alias inventory of every registered standard module.
std::vector<SourceUnit> edition_sources(const std::filesystem::path& standard);
// Aggregate builds and library publication share resolution inputs.
std::vector<SourceUnit> resolve(const std::filesystem::path& source, const std::filesystem::path& standard,
                                BuildSession* session = nullptr);
// A file prefix selected for completion can be syntactically incomplete.
// Fill it only when the importing package is allowed to see the module.
struct ModuleProbe {
    std::string alias, name;
    Span at;
    std::string module;
    std::filesystem::path file;
};
// Only the inspected root may use a recovered tree. Imports and manifests
// are always parsed strictly, even in a batch containing the same file.
std::vector<SourceUnit> resolve_document(const std::filesystem::path& source,
                                         const std::filesystem::path& standard, Query& sources,
                                         const Block& root, std::span<ModuleProbe> probes);
} // namespace hap::workspace

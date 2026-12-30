#pragma once
#include "syntax/tree.hpp"

#include <filesystem>
#include <map>

namespace hap::workspace {
class Query;
// Only analysis can select a matching library checkout. Compilation always
// receives its installed library from the toolchain.
std::filesystem::path inspection_library(const std::filesystem::path& file,
                                         const std::filesystem::path& installed, Query& query);
// The same host inventory governs edition binding and the final link.
bool available_provider(std::string_view symbol);
// Resolve a private host acceleration after recording all package imports.
void select_providers(Block& body);
struct StandardDefinition {
    unsigned line = 0;
    bool native = false;
};
std::map<std::string, StandardDefinition, std::less<>> definitions(const Block&, std::string_view module);
std::filesystem::path standard_module(const std::filesystem::path& root, std::string_view query);
} // namespace hap::workspace

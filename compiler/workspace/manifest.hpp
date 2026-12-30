#pragma once

#include "workspace/snapshot.hpp"

#include <map>
#include <set>

namespace hap::workspace::manifest {
struct Need {
    std::string name;
    Span at;
};
struct Package {
    std::filesystem::path directory;
    std::string name;
    std::wstring entry, tests;
    std::set<std::string> modules;
    std::map<std::string, Need, std::less<>> needs;
    // Set only by the installed workspace after validating its location.
    // An application manifest never acquires this identity by spelling.
    std::string owner;
    // Populated only by a verified workspace.lock. Private bundled members
    // share the release boundary. Local packages have no release identity.
    std::string library, published;
};
E optional(const E& record, const std::string& key);
E field(const E& record, const std::string& key);
std::string text(const E& value);
// Manifests use the regular parser, but accept only literal data.
E metadata(const Source& source);
E metadata(const std::filesystem::path& file, Query* snapshot = nullptr);
std::filesystem::path nearest_workspace(const std::filesystem::path& directory, Query* snapshot = nullptr);
E members(const E& workspace);
E members(const std::filesystem::path& file, Query* snapshot = nullptr);
Package package(const E& record, const std::filesystem::path& directory);
Package package(const std::filesystem::path& directory, Query* snapshot = nullptr);
} // namespace hap::workspace::manifest

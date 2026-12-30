#pragma once

#include "workspace/archive.hpp"
#include "workspace/tasks.hpp"
#include <functional>

namespace hap::workspace::dist {
struct Workspace {
    std::filesystem::path file;
    std::map<std::string, manifest::Package, std::less<>> packages;
    Pins libraries;
    // A package opened directly can use its nearest workspace even when
    // unlisted. That extra member is visible only to this entry.
    std::filesystem::path extra_entry;
    Tasks tasks;
    Profiles profiles;
    bool covers(const std::filesystem::path& directory) const;
    void check_needs() const;
    const manifest::Package* at(const std::filesystem::path& directory) const;
};

// For a canonical source directory in .hapanta/libraries, the owner is
// the workspace above that pair, even if a nested manifest appeared.
std::filesystem::path cache_workspace(const std::filesystem::path& directory);

// A package beside workspace.hap is an implicit member. An explicitly
// opened source can also be the entry into its nearest enclosing workspace.
Workspace discover(const std::filesystem::path& directory, Query* snapshot = nullptr);

struct Installation {
    Pins pins;
    std::map<std::string, Member, std::less<>> packages;
    std::set<std::string> downloaded;
    bool changed = false;
    const manifest::Package* at(const std::filesystem::path& directory) const;
    const std::string& module(const manifest::Package& p, const std::string& name) const;
};

// Only the explicit fetch command supplies a transport. The resolver can
// verify existing content, including inspection overlays, without one.
using Download = std::function<artifact::Bytes(const Pin&)>;
struct Restore {
    bool locked = false;
    Download download;
};
Installation installed(const Workspace& workspace, Query* snapshot = nullptr);
Installation fetch(const Workspace& workspace, const Restore& options);
void verify_file(const std::filesystem::path& path, std::string_view expected, Query* snapshot);
} // namespace hap::workspace::dist

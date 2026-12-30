#pragma once

#include "workspace/manifest.hpp"

#include <optional>
#include <vector>

namespace hap::workspace {
// Installed packages use the ordinary workspace and manifest grammar. The
// member list is the authority for private as well as public owners. Only
// a module registered to this owner can use native operation bindings.
class Library {
    using Package = manifest::Package;
    std::filesystem::path root;
    Query* snapshot;
    std::optional<std::set<std::string, std::less<>>> members;
    std::map<std::string, Package, std::less<>> packages;
    std::vector<std::string> active;

    Package read(const std::string& owner) const;
    const Package& load(const std::string& owner);

  public:
    explicit Library(const std::filesystem::path& directory, Query* snapshot = nullptr);
    const std::set<std::string, std::less<>>& owners();
    const Package& require(std::string_view owner);
    const Package& dependency(const manifest::Need& need);
    const Package* containing(const std::filesystem::path& file);
    const auto& loaded() const {
        return packages;
    }
    static bool registered(const Package&, std::string_view module);
    static std::string module_key(const Package&, const std::string& module);
};
} // namespace hap::workspace

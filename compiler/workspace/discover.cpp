#include "workspace/dependencies.hpp"

#include <algorithm>

namespace hap::workspace::dist {
namespace fs = std::filesystem;
namespace {
bool same(const fs::path& a, const fs::path& b) {
    return !PathOrder{}(a, b) && !PathOrder{}(b, a);
}
} // namespace
fs::path cache_workspace(const fs::path& directory) {
    const auto cache = std::adjacent_find(directory.begin(), directory.end(),
                                          [](const fs::path& dir, const fs::path& child) {
                                              return same(dir, L".hapanta") && same(child, L"libraries");
                                          });
    if (cache == directory.end())
        return {};
    fs::path root;
    for (auto part = directory.begin(); part != cache; ++part)
        root /= *part;
    return root;
}

bool Workspace::covers(const fs::path& directory) const {
    if (!extra_entry.empty())
        return same(extra_entry, directory);
    return (!file.empty() && same(directory, file.parent_path())) || at(directory);
}
void Workspace::check_needs() const {
    for (const auto& [_, package] : packages)
        for (const auto& [alias, need] : package.needs)
            if (!packages.contains(need.name) && !libraries.contains(need.name))
                fail(need.at, "dependency " + need.name + " missing from workspace.hap");
}
const manifest::Package* Workspace::at(const fs::path& directory) const {
    for (const auto& [_, package] : packages)
        if (same(package.directory, directory))
            return &package;
    return nullptr;
}
const manifest::Package* Installation::at(const fs::path& directory) const {
    for (const auto& [_, member] : packages)
        if (same(member.info.directory, directory))
            return &member.info;
    return nullptr;
}
const std::string& Installation::module(const manifest::Package& p, const std::string& name) const {
    const auto& member = packages.at(p.name);
    const auto source = member.sources.find(name);
    if (source == member.sources.end())
        throw std::invalid_argument("module " + name + " is absent from the locked library " + p.library);
    return source->second;
}

Workspace discover(const fs::path& directory, Query* snapshot) {
    Workspace result;
    auto entry = source_path(directory);
    if (const auto owner = cache_workspace(entry); !owner.empty())
        entry = owner;
    result.file = manifest::nearest_workspace(entry, snapshot);
    auto present = [&](const fs::path& path) {
        return snapshot ? snapshot->exists(path) : fs::is_regular_file(path);
    };
    auto add = [&](const fs::path& dir) {
        auto p = manifest::package(dir, snapshot);
        const auto name = p.name;
        if (!result.packages.emplace(name, std::move(p)).second)
            throw std::invalid_argument("duplicate workspace package " + name);
    };
    if (result.file.empty()) {
        if (present(entry / "package.hap"))
            add(entry);
        return result;
    }
    const auto root = result.file.parent_path();
    const auto record = manifest::metadata(result.file, snapshot);
    const auto members = manifest::members(record);
    result.libraries = declarations(record);
    if (present(root / "package.hap"))
        add(root);
    for (const auto& item : members->args) {
        const auto path = source_path(root / path_from_utf8(manifest::text(item)));
        const auto relative = path.lexically_relative(root);
        if (relative.empty() || relative == "." || *relative.begin() == ".." ||
            same(*relative.begin(), ".hapanta"))
            fail(item->at, "workspace member outside root or in the reserved .hapanta cache");
        // A member must resolve against this same workspace whether it
        // is opened directly or reached through a peer's import.
        if (!same(manifest::nearest_workspace(path, snapshot), result.file))
            fail(item->at, "workspace member belongs to a nested workspace");
        add(path);
    }
    const auto relative = entry.lexically_relative(root);
    if (!result.at(entry) && !relative.empty() && !same(*relative.begin(), ".hapanta") &&
        present(entry / "package.hap")) {
        result.extra_entry = entry;
        add(entry);
    }
    for (const auto& [name, _] : result.libraries)
        if (result.packages.contains(name))
            fail(record->at, "library " + name + " conflicts with a workspace package");
    read_tasks(result, record);
    return result;
}
} // namespace hap::workspace::dist

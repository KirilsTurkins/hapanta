#include "workspace/library.hpp"

#include "common/standard.hpp"

#include <algorithm>
#include <stdexcept>

namespace hap::workspace {
namespace fs = std::filesystem;
using manifest::Package;

namespace {
constexpr std::string_view publisher = "hapanta/";

bool identifier(std::string_view s) {
    return !s.empty() && s.front() >= 'a' && s.front() <= 'z' &&
           std::ranges::all_of(s, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); });
}
} // namespace

Library::Library(const fs::path& directory, Query* snapshot) : snapshot(snapshot) {
    if (!directory.empty())
        root = (snapshot ? source_path(directory) : fs::weakly_canonical(directory)) / "packages";
}

const std::set<std::string, std::less<>>& Library::owners() {
    if (!members) {
        const auto file = root / "workspace.hap";
        if (root.empty() || fs::weakly_canonical(file) != file)
            throw std::invalid_argument("unexpected standard workspace location " + utf8(file));
        auto list = manifest::members(file, snapshot);
        std::set<std::string, std::less<>> entries;
        for (const auto& item : list->args) {
            const auto path = manifest::text(item);
            for (const auto& part : path_from_utf8(path))
                if (!identifier(utf8(part)))
                    fail(item->at, "invalid standard package path " + path);
            if (!entries.insert(path).second)
                fail(item->at, "duplicate standard workspace member " + path);
        }
        members.emplace(std::move(entries));
    }
    return *members;
}

// Opening an installed source directly uses the same identity and dependency
// checks as an import. A similarly named package outside this tree is ordinary.
const Package* Library::containing(const fs::path& file) {
    if (root.empty())
        return nullptr;
    auto rel = file.parent_path().lexically_relative(root);
    if (rel.empty() || rel == "." || *rel.begin() == "..")
        return nullptr;
    const auto owner = utf8(rel);
    return owners().contains(owner) ? &require(owner) : nullptr;
}

Package Library::read(const std::string& owner) const {
    const auto directory = root / path_from_utf8(owner);
    const auto file = directory / "package.hap";
    if (fs::weakly_canonical(file) != file)
        throw std::invalid_argument("unexpected standard package location " + utf8(directory));
    auto p = manifest::package(directory, snapshot);
    const auto id = std::string(publisher) + owner;
    if (p.name != id)
        throw std::invalid_argument("expected installed " + id + " in " + utf8(file));

    // exposes controls imports by peers. Only the edition catalog makes
    // a name available under std, independently of this workspace interface.
    for (const auto& [_, module] : standard::modules())
        if (module.owner == owner && !p.modules.contains(std::string(module.stem)))
            throw std::invalid_argument("incorrect exposed modules in " + utf8(file) + ": missing " +
                                        std::string(module.stem));
    for (const auto& name : p.modules) {
        const auto* entry = standard::source_module(name);
        if (!identifier(name) || name == "package" || (entry && entry->owner != owner))
            throw std::invalid_argument("incorrect exposed modules in " + utf8(file) + ": " + name);
    }
    p.owner = owner;
    return p;
}

const Package& Library::dependency(const manifest::Need& need) {
    // Match an exact package identity in the workspace before constructing
    // any filesystem path. Application dependencies are never considered.
    std::string_view name = need.name;
    if (!name.starts_with(publisher) || !owners().contains(name.substr(publisher.size())))
        fail(need.at, "dependency " + need.name + " missing from standard workspace");
    return load(std::string(name.substr(publisher.size())));
}

const Package& Library::require(std::string_view owner) {
    if (!owners().contains(owner))
        throw std::invalid_argument("missing standard workspace member " + std::string(owner));
    return load(std::string(owner));
}

// Check the reachable manifest graph independently of which equations will
// survive source selection. A cycle through unused modules is still a cycle.
const Package& Library::load(const std::string& owner) {
    if (auto it = packages.find(owner); it != packages.end())
        return it->second;
    if (auto begin = std::ranges::find(active, owner); begin != active.end()) {
        std::string chain;
        for (; begin != active.end(); ++begin)
            chain += *begin + " -> ";
        throw std::invalid_argument("standard package dependency cycle: " + chain + owner);
    }
    if (active.size() >= 128)
        throw std::invalid_argument("standard package dependency nesting exceeds 128");
    auto p = read(owner);
    active.push_back(owner);
    std::set<std::string> seen;
    for (const auto& [alias, need] : p.needs) {
        if (alias == "native")
            fail(need.at, "reserved dependency name native");
        if (!seen.insert(need.name).second)
            fail(need.at, "duplicate standard dependency " + need.name);
        (void)dependency(need);
    }
    active.pop_back();
    return packages.emplace(owner, std::move(p)).first->second;
}

bool Library::registered(const Package& p, std::string_view module) {
    if (p.owner.empty())
        return false;
    const auto* entry = standard::source_module(module);
    return entry && entry->owner == p.owner;
}

std::string Library::module_key(const Package& p, const std::string& module) {
    if (p.owner.empty())
        return p.name + "/" + module;
    return registered(p, module) ? "$std/" + module : "$internal/" + p.owner + "/" + module;
}
} // namespace hap::workspace

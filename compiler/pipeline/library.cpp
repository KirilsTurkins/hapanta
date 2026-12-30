#include "pipeline/library.hpp"

#include "workspace/session.hpp"
#include "workspace/packages.hpp"

#include <algorithm>

namespace hap::pipeline {
namespace fs = std::filesystem;
namespace dist = workspace::dist;
namespace {
void retain(dist::Archive& archive, const dist::Workspace& workspace, const dist::Installation& installed,
            workspace::Query& sources, const SourceUnit& unit) {
    if (unit.module.starts_with('$') || !unit.version.empty())
        return;
    const auto slash = unit.module.rfind('/');
    const auto owner = unit.module.substr(0, slash);
    const auto stem = unit.module.substr(slash + 1);
    const auto& package = workspace.packages.at(owner);
    auto& member = archive.members[owner];
    auto& info = member.info;
    info.name = package.name;
    if (package.modules.contains(stem))
        info.modules.insert(stem);
    if (!member.sources.emplace(stem, sources.source(path_from_utf8(unit.file)).text).second)
        return;

    // Aliases include every syntactic import in the retained file before
    // declaration pruning. A tests-only dependency never enters the release.
    for (const auto& [ref, _] : unit.aliases) {
        const auto key = ref.substr(0, ref.find('.'));
        if (key == "here" || key == "std")
            continue;
        const auto& need = package.needs.at(key);
        info.needs.emplace(key, need);
        if (workspace.libraries.contains(need.name))
            archive.dependencies.emplace(need.name, installed.pins.at(need.name));
    }
}
void inspect(workspace::BuildSession& session, const workspace::manifest::Package& root,
             const fs::path& standard, bool optimize, dist::Archive* archive) {
    for (const auto& stem : root.modules) {
        dist::module_name(stem);
        const auto file = root.directory / path_from_utf8(stem + ".hap");
        if (!session.sources.exists(file) || workspace::source_path(file) != file)
            throw std::invalid_argument("missing or redirected exposed module " + stem);
        auto units = workspace::resolve(file, standard, &session);
        if (units.empty() || !std::ranges::any_of(units.back().body, [](const auto& item) {
                return item.shared &&
                       (item.kind == Statement::equation || item.kind == Statement::definition);
            }))
            throw std::invalid_argument("exposed module " + stem + " needs a shared declaration (⇐)");
        if (archive)
            for (const auto& unit : units)
                retain(*archive, session.graph.local, session.graph.external, session.sources, unit);
        check_sources(std::move(units), {file, standard, {}, {}}, optimize, sem::Root::library);
    }
}
} // namespace

void check_library(workspace::BuildSession& session, const workspace::manifest::Package& root,
                   const fs::path& standard, bool optimize) {
    inspect(session, root, standard, optimize, nullptr);
}

dist::Archive library(const fs::path& directory, const fs::path& standard, bool optimize) {
    const auto base = fs::canonical(directory);
    workspace::BuildSession session(base);
    const auto root = session.graph.local.at(base);
    if (!root || root->modules.empty())
        throw std::invalid_argument("a library needs a package.hap with at least one exposed module");
    return library(session, *root, standard, optimize);
}
dist::Archive library(workspace::BuildSession& session, const workspace::manifest::Package& root,
                      const fs::path& standard, bool optimize) {
    dist::Archive result;
    result.name = root.name;
    inspect(session, root, standard, optimize, &result);
    return result;
}
} // namespace hap::pipeline

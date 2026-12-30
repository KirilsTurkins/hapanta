#include "workspace/tasks.hpp"

#include "hir/version.hpp"
#include "workspace/dependencies.hpp"

#include <algorithm>

namespace hap::workspace::dist {
bool builtin_task(std::string_view name) {
    return name == "check" || name == "test" || name == "build" || name == "verify";
}
bool builtin_profile(std::string_view name) {
    return name == "release" || name == "dev" || name == "debug";
}
namespace {
using manifest::field;
using manifest::optional;
using manifest::text;

void fields(const E& item, std::initializer_list<std::string_view> names) {
    if (item->kind != Syntax::record)
        fail(item->at, "expected a workspace task or profile record");
    for (const auto& key : item->labels)
        if (std::ranges::find(names, key) == names.end())
            fail(field(item, key)->at, "unknown workspace task or profile field " + key);
}
std::string name_of(const E& item) {
    const auto value = field(item, "name");
    const auto name = text(value);
    if (name.size() > 64 || name.front() < 'a' || name.front() > 'z' ||
        name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") != name.npos)
        fail(value->at, "expected a name starting with a lowercase letter, using a-z, 0-9, - or _");
    return name;
}
std::string setting(const E& item, const std::string& key, const std::string& fallback = {}) {
    const auto value = optional(item, key);
    return value ? text(value) : fallback;
}
template <class Visit> void each(const E& record, const std::string& key, Visit visit) {
    if (const auto list = optional(record, key)) {
        if (list->kind != Syntax::stack && list->kind != Syntax::strand)
            fail(list->at, key + " must be a list");
        if (list->args.empty())
            fail(list->at, key + " must not be empty");
        for (const auto& value : list->args)
            visit(value);
    }
}
std::vector<std::string> strings(const E& item, const std::string& key) {
    std::set<std::string> seen;
    std::vector<std::string> result;
    each(item, key, [&](const E& value) {
        const auto word = text(value);
        if (word.find('\0') != word.npos)
            fail(value->at, "invalid NUL in " + key);
        if (key != "args" && !seen.insert(word).second)
            fail(value->at, "duplicate " + key + " entry " + word);
        result.push_back(word);
    });
    return result;
}
Task task(const Workspace& graph, const E& item) {
    fields(item,
           {"name", "action", "depends", "packages", "profile", "version", "id", "args", "description"});
    Task result;
    auto& [action, depends, packages, profile, version, id, arguments, requires_run, description] = result;
    description = setting(item, "description");
    if (std::ranges::any_of(description, [](unsigned char ch) { return ch < 32 || ch == 127; }))
        fail(field(item, "description")->at,
             "task description must be a single line without control characters");
    action = setting(item, "action");
    depends = strings(item, "depends");
    packages = strings(item, "packages");
    profile = setting(item, "profile");
    version = setting(item, "version");
    id = setting(item, "id");
    arguments = strings(item, "args");
    if (action.empty()) {
        if (depends.empty() || item->labels.size() != (description.empty() ? 2u : 3u))
            fail(item->at, "an aggregate task requires name and depends and may include a description");
        return result;
    }
    const bool pack = action == "pack", library = action == "library", run = action == "run";
    requires_run = run;
    if (!pack && !library && !run && action != "check" && action != "test" && action != "build")
        fail(item->at, "unknown workspace task action " + action);
    if (!profile.empty() && !builtin_profile(profile) && !graph.profiles.contains(profile))
        fail(item->at, "unknown build profile " + profile);
    if ((pack || run) && packages.size() != 1)
        fail(item->at, action + " requires exactly one package in packages");
    if (library && packages.empty())
        fail(item->at, "library requires packages");
    if (pack && !hir::application_id(id))
        fail(item->at, "pack requires a valid application id");
    if (!pack && !id.empty())
        fail(item->at, "id requires a pack task");
    if (pack && !hir::release_label(version))
        fail(item->at, "pack requires an application version such as 1 or 1.0.0");
    if (library && !hir::library_version(version))
        fail(item->at, "library requires an exact version such as 1.0 or 1.0.0");
    if (!pack && !library && !version.empty())
        fail(item->at, "version requires a pack or library task");
    if (!run && !arguments.empty())
        fail(item->at, "args requires a run task");
    for (const auto& name : packages) {
        const auto package = graph.packages.find(name);
        if (package == graph.packages.end() || package->second.directory == graph.extra_entry)
            fail(item->at, "unknown workspace task package " + name);
        if ((pack || run) && package->second.entry.empty())
            fail(item->at, name + " needs an application entry for " + action);
        if (library) {
            if (package->second.modules.empty())
                fail(item->at, name + " needs exposed modules for library");
            try {
                library_name(name);
            } catch (const std::invalid_argument& error) {
                fail(item->at, error.what());
            }
        }
    }
    return result;
}
} // namespace

void read_tasks(Workspace& graph, const E& record) {
    each(record, "profiles", [&](const E& item) {
        fields(item, {"name", "base", "cpu"});
        const auto name = name_of(item);
        Profile profile{setting(item, "base", "release"), setting(item, "cpu", "native")};
        if (!builtin_profile(profile.base))
            fail(item->at, "profile base must be release, dev or debug");
        if (profile.cpu != "native" && profile.cpu != "scalar" && profile.cpu != "sse2" &&
            profile.cpu != "max256")
            fail(item->at, "profile cpu must be native, scalar, sse2 or max256");
        if (builtin_profile(name) || !graph.profiles.emplace(name, profile).second)
            fail(item->at, "duplicate or reserved build profile " + name);
    });
    std::map<std::string, Span> locations;
    each(record, "tasks", [&](const E& item) {
        const auto name = name_of(item);
        if (builtin_task(name) || name == "clean" || !locations.emplace(name, item->at).second)
            fail(item->at, "duplicate or reserved workspace task " + name);
        graph.tasks.emplace(name, task(graph, item));
    });

    // Validate the entire declaration, including branches that this invocation
    // will not select. Fetch, inspection and builds agree on the same graph.
    std::vector<std::string> path;
    std::map<std::string, size_t> depth;
    auto visit = [&](auto& recurse, const std::string& name) -> size_t {
        if (builtin_task(name))
            return 0;
        if (const auto found = depth.find(name); found != depth.end())
            return found->second;
        const auto i = graph.tasks.find(name);
        if (i == graph.tasks.end())
            fail(locations.at(path.back()), "unknown task " + name + " required by " + path.back());
        if (const auto at = std::ranges::find(path, name); at != path.end()) {
            std::string chain;
            for (auto item = at; item != path.end(); ++item)
                chain += *item + " -> ";
            fail(locations.at(name), "workspace task cycle: " + chain + name);
        }
        if (path.size() >= 128)
            fail(locations.at(name), "workspace task nesting exceeds 128");
        path.push_back(name);
        size_t height = 1;
        for (const auto& dependency : i->second.depends) {
            height = std::max(height, 1 + recurse(recurse, dependency));
            if (!builtin_task(dependency) && graph.tasks.at(dependency).requires_run)
                i->second.requires_run = true;
        }
        if (height > 128)
            fail(locations.at(name), "workspace task nesting exceeds 128");
        path.pop_back();
        depth.emplace(name, height);
        return height;
    };
    for (const auto& [name, _] : graph.tasks)
        visit(visit, name);
}
} // namespace hap::workspace::dist

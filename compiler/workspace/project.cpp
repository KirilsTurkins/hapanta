#include "workspace/project.hpp"
#include "workspace/manifest.hpp"

#include <algorithm>

namespace hap::workspace {
namespace fs = std::filesystem;
namespace {
// A root profile belongs only to its own entry. In a multi-application
// workspace each profile explicitly names its member directory.
E development_profile(const fs::path& directory, Query* sources = nullptr) {
    auto file = manifest::nearest_workspace(directory, sources);
    if (file.empty())
        return {};
    auto workspace = manifest::metadata(file, sources);
    const auto members = manifest::members(workspace);
    auto label = std::ranges::find(workspace->labels, "development");
    if (label == workspace->labels.end())
        return {};
    auto profiles = workspace->args[label - workspace->labels.begin()];
    const auto root = file.parent_path();
    // A project generator can pass a directory ending in a separator.
    // Compare the directory containing the manifest in both cases.
    const auto app = fs::absolute(directory / "package.hap").lexically_normal().parent_path();
    if (profiles->kind == Syntax::record)
        return root == app ? profiles : E{};
    if (profiles->kind != Syntax::stack && profiles->kind != Syntax::strand)
        fail(profiles->at, "expected a development record or a list of member profiles");

    std::set<std::string> available;
    for (const auto& member : members->args)
        available.insert(manifest::text(member));
    E selected;
    for (const auto& profile : profiles->args) {
        auto name = manifest::text(manifest::field(profile, "member"));
        if (!available.erase(name))
            fail(profile->at, "development profile names an unknown or duplicate workspace member");
        if (root / path_from_utf8(name) == app)
            selected = profile;
    }
    return selected;
}
} // namespace

bool Project::has(std::wstring_view role) const {
    return std::ranges::find(grants, role) != grants.end();
}
Project project(const fs::path& directory, bool development, Query* sources) {
    const auto record = manifest::metadata(directory / "package.hap", sources);
    const auto package = manifest::package(record, directory);
    Project info = development ? launch_profile(directory, sources) : Project{};
    info.entry = package.entry;
    if (auto resources = manifest::optional(record, "resources")) {
        if (resources->kind != Syntax::record || package.entry.empty())
            fail(resources->at, "resources requires an application entry and a record of relative files");
        for (size_t i = 0; i < resources->args.size(); ++i) {
            const auto& item = resources->args[i];
            const auto name = manifest::text(item);
            const auto file = path_from_utf8(name);
            if (file.has_root_path() || name.find_first_of("\\:") != std::string::npos ||
                name.find("//") != std::string::npos || name.find('\0') != std::string::npos)
                fail(item->at, "expected a relative resource file");
            auto path = directory;
            for (const auto& part : file) {
                if (part.empty() || part == "." || part == "..")
                    fail(item->at, "expected a relative resource file without . or ..");
                path /= part;
                if (fs::is_symlink(path))
                    fail(item->at, "resource path cannot include a symbolic link");
            }
            if (!fs::is_regular_file(path) || !info.resources.emplace(resources->labels[i], path).second)
                fail(item->at, "missing or duplicate application resource");
        }
    }
    info.tests = package.tests.empty() ? L"tests" : package.tests;
    return info;
}
Project launch_profile(const fs::path& directory, Query* sources) {
    Project info;
    auto profile = development_profile(directory, sources);
    if (!profile)
        return info;
    auto list = [](const E& node) {
        if (node->kind != Syntax::stack && node->kind != Syntax::strand)
            fail(node->at, "profile field must be a list of names");
        std::vector<std::wstring> result;
        for (auto& item : node->args) {
            auto name = path_from_utf8(manifest::text(item)).wstring();
            if (std::find(result.begin(), result.end(), name) != result.end())
                fail(item->at, "duplicate profile entry");
            result.push_back(std::move(name));
        }
        return result;
    };
    info.grants = list(manifest::field(profile, "grants"));
    for (size_t i = 0; i < profile->labels.size(); ++i) {
        if (profile->labels[i] == "files") {
            const auto& setting = profile->args[i];
            if (!info.has(L"files"))
                fail(setting->at, "a files setting needs the files grant");
            auto value = manifest::text(setting);
            if (value != "read:." && value != "replace:." && value != "rw:." && value != "manage:.")
                fail(setting->at, "expected read:., replace:., rw:. or manage:. for the working directory");
            info.files = path_from_utf8(value).wstring();
        }
        if (profile->labels[i] == "rights")
            info.rights = list(profile->args[i]);
        if (profile->labels[i] == "outbox") {
            if (manifest::text(profile->args[i]) != "database" || !info.has(L"database") ||
                !info.has(L"queue"))
                fail(profile->args[i]->at, "the outbox needs a database and queue grant");
            info.transactional_queue = true;
        }
    }
    return info;
}
std::map<std::string, Span> entry_grants(const fs::path& source, Query& sources) {
    const auto directory = source.parent_path();
    const auto manifest = directory / "package.hap";
    if (!sources.exists(manifest))
        return {};
    const auto entry = workspace::manifest::package(directory, &sources).entry;
    const auto stem = source.stem();
    const PathOrder less;
    if (entry.empty() || less(stem, entry) || less(entry, stem))
        return {};
    auto profile = development_profile(directory, &sources);
    if (!profile)
        return {};
    auto grants = manifest::field(profile, "grants");
    if (grants->kind != Syntax::stack && grants->kind != Syntax::strand)
        return {};
    std::map<std::string, Span> result;
    for (const auto& item : grants->args) {
        if (item->kind != Syntax::text || item->text.empty())
            continue;
        auto at = item->at;
        ++at.column;
        ++at.utf16_column;
        result.emplace(item->text, std::move(at));
    }
    return result;
}
} // namespace hap::workspace

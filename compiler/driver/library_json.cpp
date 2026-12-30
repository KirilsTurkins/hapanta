#include "driver/library_json.hpp"
#include "artifact/json.hpp"

#include <iostream>
#include <sstream>

namespace hap::driver::library_json {
namespace fs = std::filesystem;
namespace dist = workspace::dist;
namespace {
using json::Fields;
template <class Write> void report(bool ok, Write write) {
    std::ostringstream data;
    data << '{';
    json::Fields fields(data);
    fields.count("schema", 1);
    fields.flag("ok", ok);
    write(fields);
    std::cout << data.str() << "}\n";
}

void release(Fields& item, const dist::Pin& pin) {
    item.text("name", pin.name);
    item.text("version", dist::asset(pin.release).version);
    item.text("release", pin.release);
    if (!pin.sha256.empty())
        item.text("sha256", pin.sha256);
}
void package(Fields& item, const workspace::manifest::Package& p) {
    item.text("name", p.name);
    item.list("exposes", p.modules, quote_json);
    item.object("needs", [&](Fields& aliases) {
        for (const auto& [alias, dep] : p.needs)
            aliases.text(alias, dep.name);
    });
}
} // namespace

void workflows(Fields& root, const dist::Tasks& tasks, const dist::Profiles& profiles, std::string_view key) {
    root.records("profiles", profiles, [](Fields& item, const auto& row) {
        item.text("name", row.first);
        item.text("base", row.second.base);
        item.text("cpu", row.second.cpu);
    });
    root.records(key, tasks, [](Fields& item, const auto& row) {
        const auto& task = row.second;
        item.text("name", row.first);
        if (!task.description.empty())
            item.text("description", task.description);
        item.text("action", task.action);
        item.list("depends", task.depends, quote_json);
        item.list("packages", task.packages, quote_json);
        if (!task.profile.empty())
            item.text("profile", task.profile);
        if (!task.version.empty())
            item.text("version", task.version);
        if (!task.id.empty())
            item.text("id", task.id);
        if (task.action == "run")
            item.list("args", task.arguments, quote_json);
        item.flag("requiresAllowRun", task.requires_run);
    });
}

void graph(const dist::Workspace& workspace, const dist::Installation* restored) {
    // Summarize dependencies of the whole release, including imports made
    // through private helpers. Never expose a bundled helper as a provider.
    std::map<std::string, std::set<std::string>> edges;
    if (restored)
        for (const auto& [_, member] : restored->packages)
            for (const auto& entry : member.info.needs) {
                const auto& dependency = restored->packages.at(entry.second.name).info.library;
                if (dependency != member.info.library)
                    edges[member.info.library].insert(dependency);
            }
    report(true, [&](Fields& root) {
        root.text("workspace", utf8(workspace.file));
        if (restored) {
            root.text("lock", utf8(workspace.file.parent_path() / "workspace.lock"));
            root.flag("changed", restored->changed);
        }
        root.records("packages", workspace.packages, [](Fields& item, const auto& row) {
            const auto& p = row.second;
            package(item, p);
            item.text("directory", utf8(p.directory));
            if (!p.entry.empty())
                item.text("entry", utf8(fs::path(p.entry)) + ".Main");
            if (!p.tests.empty())
                item.text("tests", utf8(fs::path(p.tests)));
        });
        workflows(root, workspace.tasks, workspace.profiles, "tasks");
        root.records("libraries", restored ? restored->pins : workspace.libraries,
                     [&](Fields& item, const auto& row) {
                         const auto& pin = row.second;
                         release(item, pin);
                         item.flag("direct", workspace.libraries.contains(pin.name));
                         if (restored) {
                             const auto& provider = restored->packages.at(pin.name).info;
                             item.text("directory", utf8(provider.directory));
                             item.flag("downloaded", restored->downloaded.contains(pin.name));
                             item.list("exposes", provider.modules, quote_json);
                             item.list("dependencies", edges[pin.name], quote_json);
                         }
                     });
    });
}

void archive(const fs::path& path, const dist::Archive& archive, artifact::View bytes, bool inspect) {
    report(true, [&](Fields& root) {
        root.text("name", archive.name);
        root.text("version", archive.version);
        root.text("file", utf8(fs::absolute(path)));
        root.text("sha256", artifact::hex(artifact::sha256(bytes)));
        root.count("bytes", bytes.size());
        if (!inspect) {
            root.count("packages", archive.members.size());
            root.count("libraries", archive.dependencies.size());
            return;
        }
        root.records("libraries", archive.dependencies,
                     [](Fields& item, const auto& row) { release(item, row.second); });
        root.records("packages", archive.members, [&](Fields& item, const auto& row) {
            const auto& member = row.second;
            const bool published = row.first == archive.name;
            package(item, member.info);
            item.flag("root", published);
            item.records("modules", member.sources, [&](Fields& out, const auto& module) {
                out.text("name", module.first);
                out.flag("public", published && member.info.modules.contains(module.first));
                out.count("bytes", module.second.size());
                out.text("sha256", artifact::hex(artifact::sha256(artifact::view(module.second))));
            });
        });
    });
}

void failure(const std::exception& error) {
    report(false, [&](Fields& root) { root.text("error", error.what()); });
}
void diagnostic(Fields& parent, const Diagnostic& error) {
    parent.object("diagnostic", [&](Fields& d) {
        const auto& at = error.where;
        d.text("message", error.message);
        d.text("file", at.file);
        d.count("line", at.line - 1);
        d.count("column", at.column - 1);
        d.count("utf16Column", at.utf16_column - 1);
    });
}
void failure(const Diagnostic& error) {
    report(false, [&](Fields& root) {
        root.text("error", error.what());
        diagnostic(root, error);
    });
}
} // namespace hap::driver::library_json

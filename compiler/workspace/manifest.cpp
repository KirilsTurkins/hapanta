#include "workspace/manifest.hpp"

#include <algorithm>

namespace hap::workspace::manifest {
namespace fs = std::filesystem;
E optional(const E& rec, const std::string& key) {
    if (rec->kind != Syntax::record)
        fail(rec->at, "manifest expects a literal record");
    for (size_t i = 0; i < rec->labels.size(); ++i)
        if (rec->labels[i] == key)
            return rec->args[i];
    return {};
}
E field(const E& rec, const std::string& key) {
    if (auto value = optional(rec, key))
        return value;
    fail(rec->at, "missing manifest field " + key);
}
std::string text(const E& e) {
    if (e->kind != Syntax::text || e->text.empty())
        fail(e->at, "expected nonempty literal text");
    return e->text;
}
namespace {
void literal(const E& x) {
    switch (x->kind) {
    case Syntax::text:
    case Syntax::number:
        return;
    case Syntax::record:
    case Syntax::stack:
    case Syntax::strand:
        for (auto& item : x->args)
            literal(item);
        return;
    default:
        fail(x->at, "manifest data must be literal");
    }
}

std::wstring module(const E& value, bool entry) {
    auto name = text(value);
    if (entry) {
        if (!name.ends_with(".Main"))
            fail(value->at, "expected a module and .Main");
        name.erase(name.size() - 5);
    }
    if (name.empty() || name.size() > 96 ||
        name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") !=
            name.npos)
        fail(value->at, entry ? "expected a module and .Main" : "expected a module name");
    return path_from_utf8(name).wstring();
}

E record(const Block& tree, const std::string& file) {
    if (tree.size() != 1 || tree[0].kind != Statement::result || tree[0].value->kind != Syntax::record)
        throw std::runtime_error(file + " needs one literal record");
    auto rec = tree[0].value;
    literal(rec);
    return rec;
}
} // namespace
E metadata(const Source& source) {
    return record(parse(source), source.file);
}
E metadata(const fs::path& file, Query* snapshot) {
    return record(parse_file(file, snapshot), utf8(file));
}
// Both the package resolver and the language tools must observe the same missing
// file probes. A workspace can start in the entry package itself.
fs::path nearest_workspace(const fs::path& directory, Query* snapshot) {
    auto root = fs::absolute(directory).lexically_normal();
    for (;;) {
        auto file = root / "workspace.hap";
        if (snapshot ? snapshot->exists(file) : fs::is_regular_file(file))
            return file;
        if (root == root.root_path())
            return {};
        root = root.parent_path();
    }
}
E members(const fs::path& file, Query* snapshot) {
    return members(metadata(file, snapshot));
}
E members(const E& workspace) {
    for (const auto& key : workspace->labels)
        if (key != "members" && key != "libraries" && key != "development" && key != "tasks" &&
            key != "profiles")
            fail(field(workspace, key)->at, "unknown workspace field " + key);
    auto list = optional(workspace, "members");
    if (!list)
        return std::make_shared<Expr>(Expr{Syntax::stack, workspace->at});
    if (list->kind != Syntax::strand && list->kind != Syntax::stack)
        fail(list->at, "workspace members must be a list");
    for (const auto& item : list->args) {
        const auto spelling = text(item);
        const auto folder = path_from_utf8(spelling);
        if (folder.has_root_path() || spelling.find_first_of("\\:") != std::string::npos ||
            spelling.find('\0') != std::string::npos || spelling.find("//") != std::string::npos ||
            std::ranges::any_of(
                folder, [](const fs::path& part) { return part.empty() || part == "." || part == ".."; }))
            fail(item->at, "workspace member must be a relative directory path without . or ..");
    }
    return list;
}
Package package(const fs::path& dir, Query* snapshot) {
    return package(metadata(dir / "package.hap", snapshot), dir);
}
Package package(const E& manifest, const fs::path& dir) {
    Package p;
    p.directory = dir;
    p.name = text(field(manifest, "name"));
    if (p.name.starts_with("$"))
        fail(manifest->at, "reserved internal package identity");
    for (const auto& key : manifest->labels)
        if (key != "name" && key != "needs" && key != "exposes" && key != "entry" && key != "tests" &&
            key != "resources")
            fail(field(manifest, key)->at, "unknown package field " + key);
    if (auto entry = optional(manifest, "entry"))
        p.entry = module(entry, true);
    if (auto tests = optional(manifest, "tests"))
        p.tests = module(tests, false);
    if (auto exposed = optional(manifest, "exposes")) {
        if (exposed->kind != Syntax::stack && exposed->kind != Syntax::strand)
            fail(exposed->at, "exposes must be a list of module names");
        for (auto& module : exposed->args)
            if (!p.modules.insert(text(module)).second)
                fail(module->at, "duplicate exposed module");
    }
    auto deps = optional(manifest, "needs");
    if (!deps)
        return p;
    if (deps->kind != Syntax::record)
        fail(deps->at, "needs must be a record");
    for (size_t i = 0; i < deps->labels.size(); ++i) {
        auto& key = deps->labels[i];
        if (key == "std" || key == "here" || key == "native")
            fail(deps->at, "reserved dependency name " + key);
        auto& dep = deps->args[i];
        if (dep->kind != Syntax::text)
            fail(dep->at, "needs maps an alias to a package name. Declare exact library releases in "
                          "workspace.hap. Version ranges are not supported");
        if (!p.needs.emplace(key, Need{text(dep), dep->at}).second)
            fail(dep->at, "duplicate dependency alias " + key);
    }
    return p;
}
} // namespace hap::workspace::manifest

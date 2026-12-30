#include "workspace/packages.hpp"
#include "workspace/catalog.hpp"
#include "workspace/session.hpp"
#include "workspace/library.hpp"
#include "workspace/reachability.hpp"
#include "common/standard.hpp"

#include <algorithm>
#include <functional>
#include <set>

namespace hap::workspace {
namespace fs = std::filesystem;
namespace {
using manifest::Need;
using manifest::Package;

using Visit = std::function<void(const std::string&, const Span&)>;
void references(const E& x, const Visit& visit) {
    if (!x)
        return;
    if (x->kind == Syntax::field) {
        auto name = qualified_name(x);
        // A nested path can extend a module which also has members of
        // its own. Visit the member once, skipping intermediate namespaces
        // and any later record selections on the value it produces.
        const auto dots = std::count(name.begin(), name.end(), '.');
        if (name.starts_with("std.")) {
            if ((dots == 2 && !standard::module(name)) ||
                (dots == 3 && standard::module(std::string_view(name).substr(0, name.rfind('.')))))
                visit(name, x->at);
        } else if (dots == 2)
            visit(name, x->at);
    }
    for (auto& item : x->args)
        references(item, visit);
}
void references(const Block& block, const Visit& visit) {
    for (auto& stmt : block) {
        references(stmt.left, visit);
        references(stmt.right, visit);
        references(stmt.value, visit);
        references(stmt.body, visit);
    }
}

// Dependencies precede their callers. Traverse in reverse so each
// imported unit sees requests from every one of its consumers.
void accessible(std::vector<SourceUnit>& units) {
    std::set<std::string> requested;
    for (size_t i = units.size(); i-- > 0;) {
        auto& u = units[i];
        if (i + 1 < units.size())
            prune_import(u, requested);
        references(u.body, [&](const std::string& ref, const Span&) {
            if (auto p = u.aliases.find(ref); p != u.aliases.end())
                requested.insert(p->second);
        });
    }
}
class Resolver {
    Query* snapshot = nullptr;
    const Block* inspected_root = nullptr;
    std::span<ModuleProbe> probes;
    // Populated for the duration of a package traversal. Standalone
    // sources and the installed standard library have their own scopes.
    const PackageGraph* graph = nullptr;
    std::vector<SourceUnit> units;
    std::set<fs::path> active, complete;
    Library library;
    std::set<std::string> native_members;
    bool is_file(const fs::path& path) const {
        return snapshot ? snapshot->exists(path) : fs::is_regular_file(path);
    }
    const Package& dependency(const Package& parent, const Need& need, const Span& at) {
        if (!parent.owner.empty())
            return library.dependency(need);
        const auto& [local, external] = *graph;
        if (parent.library.empty()) {
            if (const auto i = local.packages.find(need.name); i != local.packages.end())
                return i->second;
            if (!local.libraries.contains(need.name))
                fail(at, "dependency " + need.name + " missing from workspace.hap");
        }
        // Each published edge has already been checked against its own
        // archive. It can never pick up a consumer's local package.
        const auto i = external.packages.find(need.name);
        if (i == external.packages.end())
            fail(at, "missing locked library " + need.name + ". Run hapanta fetch");
        return i->second.info;
    }
    // Real references and incomplete import probes follow exactly the same
    // needs and exposes edges, in an application or the installed workspace.
    const Package* imported_package(const Package& parent, const std::string& alias, const std::string& name,
                                    const Span& at) {
        if (alias == "here")
            return &parent;
        const auto remote = parent.needs.find(alias);
        if (remote == parent.needs.end())
            return nullptr;
        const auto& dep = dependency(parent, remote->second, at);
        if (!dep.modules.contains(name))
            fail(at, name + " is private to " + dep.name);
        return &dep;
    }
    fs::path module_path(const Package& dep, const std::string& name, const Span& at) const {
        auto location = dep.directory / path_from_utf8(name + ".hap");
        if (!dep.library.empty() && !graph->external.packages.at(dep.name).sources.contains(name))
            fail(at, "module " + name + " absent from the locked library " + dep.library);
        if (!is_file(location))
            fail(at, "missing module " + name + " in " + dep.name +
                         (dep.library.empty() ? "" : ". Run hapanta fetch"));
        const auto located = snapshot ? source_path(location) : fs::weakly_canonical(location);
        const auto base = snapshot ? source_path(dep.directory) : fs::weakly_canonical(dep.directory);
        if (located.parent_path() != base ||
            ((!dep.owner.empty() || !dep.library.empty()) && located != location))
            fail(at, "module outside the package");
        return location;
    }
    void complete_imports(const Package& p) {
        for (auto& probe : probes) {
            try {
                const auto* dep = imported_package(p, probe.alias, probe.name, probe.at);
                if (!dep)
                    continue;
                auto file = module_path(*dep, probe.name, probe.at);
                if (!dep->library.empty())
                    dist::verify_file(file, graph->external.module(*dep, probe.name), snapshot);
                probe.file = std::move(file);
                probe.module = Library::module_key(*dep, probe.name);
            } catch (const Diagnostic&) {
                // A failed probe is not a second diagnostic. A real reference
                // still has to resolve below with the same visibility rules.
            }
        }
    }
    void visit(const Package& p, const fs::path& source) {
        const auto file = snapshot ? source_path(source) : fs::weakly_canonical(source);
        if (!p.owner.empty() && (file.parent_path() != p.directory || file.filename() != source.filename()))
            throw std::invalid_argument("unexpected standard source location " + utf8(source));
        if (complete.contains(file))
            return;
        if (!active.insert(file).second)
            throw std::invalid_argument("module dependency cycle at " + utf8(source));
        if (active.size() > 128)
            throw std::invalid_argument("module dependency nesting exceeds 128");
        if (active.size() == 1 && !probes.empty())
            complete_imports(p);
        SourceUnit unit;
        unit.module = Library::module_key(p, utf8(source.stem()));
        unit.version = p.published;
        if (!p.library.empty()) {
            const auto& expected = graph->external.module(p, utf8(source.stem()));
            if (file.parent_path() != p.directory)
                throw std::invalid_argument("unexpected library source location " + utf8(source));
            dist::verify_file(file, expected, snapshot);
            unit.file = utf8(file);
            // Compile the actual verified bytes. Never reopen the loose
            // source between verification and parsing.
            unit.body = snapshot ? snapshot->parsed(file) : parse(Source{unit.file, expected});
        } else {
            unit.file = snapshot ? snapshot->source(file).file : utf8(file);
            unit.body = inspected_root && active.size() == 1 ? *inspected_root : parse_file(file, snapshot);
        }
        if (Library::registered(p, utf8(source.stem()))) {
            const auto mod = utf8(source.stem());
            for (auto& [name, decl] : definitions(unit.body, mod))
                if (decl.native)
                    native_members.insert(name);
        }
        references(unit.body, [&](const std::string& ref, const Span& at) {
            const auto one = ref.find('.');
            const auto last = ref.rfind('.');
            const auto alias = ref.substr(0, one);
            auto name = ref.substr(one + 1, last - one - 1);
            const auto item = ref.substr(last + 1);
            const Package* dep = nullptr;
            if (alias == "std") {
                if (!p.owner.empty())
                    fail(at, "standard source must use here or a declared dependency for " + ref);
                const auto* member = hap::standard::lookup(ref);
                if (!member)
                    fail(at, "unsupported standard verb or valence " + ref + hap::standard::path_hint(ref));
                name = member->stem;
                dep = &library.require(member->owner);
            } else {
                dep = imported_package(p, alias, name, at);
            }
            if (!dep)
                return;
            visit(*dep, module_path(*dep, name, at));
            if (alias == "std" && native_members.contains(ref))
                return;
            unit.aliases[ref] = Library::module_key(*dep, name) + "." + item;
        });
        if (unit.module.starts_with("$std/"))
            select_providers(unit.body);
        active.erase(file);
        complete.insert(file);
        units.push_back(std::move(unit));
    }

  public:
    explicit Resolver(const fs::path& directory, Query* sources = nullptr, const Block* root = nullptr,
                      std::span<ModuleProbe> imports = {})
        : snapshot(sources), inspected_root(root), probes(imports), library(directory, sources) {}
    std::vector<SourceUnit> standard_sources(const fs::path& root, const std::set<std::string>& names) {
        std::set<fs::path> loaded;
        for (const auto& name : names) {
            const auto file = standard_module(root, name);
            if (!loaded.insert(file).second)
                continue;
            auto* member = hap::standard::lookup(name);
            if (!member)
                throw std::invalid_argument("expected standard member " + name);
            visit(library.require(member->owner), file);
        }
        return std::move(units);
    }
    std::vector<SourceUnit> resolve(const fs::path& file) {
        auto dir = file.parent_path();
        if (dir.empty())
            dir = ".";
        if (file.extension() == ".hap" && file.filename() != "package.hap" && is_file(file)) {
            const auto opened = snapshot ? source_path(file) : fs::weakly_canonical(file);
            if (auto owner = library.containing(opened)) {
                visit(*owner, opened);
                accessible(units);
                return std::move(units);
            }
        }
        // A directly opened cached file is always a library module. A
        // deleted package.hap must never turn it into a standalone script.
        const auto directory = source_path(dir);
        const auto owner = dist::cache_workspace(directory);
        if (owner.empty()) {
            const auto manifest = dir / "package.hap";
            if (!(snapshot ? is_file(manifest) : fs::exists(manifest))) {
                Package standalone;
                standalone.name = "$file";
                standalone.directory = dir;
                visit(standalone, file);
                accessible(units);
                return std::move(units);
            }
            // A self-contained source can be packed independently of the
            // developer's workspace profile.
            auto entry = manifest::package(directory, snapshot);
            if (entry.needs.empty()) {
                visit(entry, file);
                accessible(units);
                return std::move(units);
            }
        }
        if (snapshot) {
            const auto view = snapshot->packages(directory);
            return member(file, *view);
        }
        return member(file, PackageGraph(directory));
    }

    std::vector<SourceUnit> member(const fs::path& file, const PackageGraph& view) {
        const auto directory = source_path(file).parent_path();
        auto root = view.local.at(directory);
        if (!root)
            root = view.external.at(directory);
        if (!root && !dist::cache_workspace(directory).empty())
            throw std::invalid_argument("cached package is outside the workspace lock. Run hapanta fetch");
        if (!root)
            throw std::invalid_argument("package is outside the active workspace: " + utf8(directory));
        graph = &view;
        visit(*root, file);
        graph = nullptr;
        accessible(units);
        return std::move(units);
    }
};
} // namespace
std::set<std::string> used_standard(const std::vector<SourceUnit>& units) {
    std::set<std::string> names;
    // Use the same pruned imports as compilation. Shared local helpers
    // can be called without a qualifier from their own standard module.
    for (auto& unit : units) {
        references(unit.body, [&](const std::string& ref, const Span&) {
            if (hap::standard::lookup(ref))
                names.insert(ref);
        });
        if (!unit.module.starts_with("$std/"))
            continue;
        const auto& source = *standard::source_module(std::string_view(unit.module).substr(5));
        const auto prefix = std::string(source.name) + ".";
        for (auto& statement : unit.body)
            if (statement.shared && hap::standard::lookup(prefix + statement.name))
                names.insert(prefix + statement.name);
    }
    return names;
}
// Count distinct importing source units before application pruning. This
// is an edition-wide visibility check, independent of which programs ran.
std::map<std::string, StandardHelper> standard_helpers(const fs::path& root) {
    std::set<std::string> names;
    for (const auto& [name, _] : standard::catalog())
        names.emplace(name);
    auto units = Resolver(root).standard_sources(root, names);
    const auto packages = fs::weakly_canonical(root / "packages");
    constexpr std::string_view internal = "$internal/";
    std::map<std::string, StandardHelper> result;
    for (const auto& unit : units) {
        if (unit.module.starts_with(internal)) {
            const auto prefix = unit.module.substr(internal.size()) + ".";
            for (const auto& s : unit.body)
                if (s.shared && (s.kind == Statement::definition || s.kind == Statement::equation))
                    result.try_emplace(prefix + s.name, StandardHelper{s.at.line, {}});
        }
        // The resolver emits imported units first. A qualified reference
        // must therefore name an existing, shared definition.
        const auto caller =
            path_from_utf8(unit.file).lexically_relative(packages).replace_extension().generic_string();
        for (const auto& [ref, key] : unit.aliases) {
            if (!key.starts_with(internal))
                continue;
            const auto found = result.find(key.substr(internal.size()));
            if (found == result.end())
                throw std::invalid_argument(caller + " imports an unknown or local helper " + ref);
            found->second.callers.insert(caller);
        }
    }
    return result;
}

// Enumerate possible bindings in installed source, before inlining and
// dead-code elimination. Resolve the same local names, laws, private
// modules and imported aliases as accessible(). No source is executed.
std::map<std::string, StandardBinding> standard_bindings(const fs::path& root,
                                                         const std::set<std::string>& names) {
    auto units = Resolver(root).standard_sources(root, names);
    using Edges = std::set<std::string>;
    std::map<std::string, Edges> graph;
    std::set<std::string> direct;
    for (const auto& unit : units) {
        const auto prefix = unit.module + ".";
        for (const auto& s : unit.body) {
            const bool law = s.kind == Statement::law && s.left->kind == Syntax::call;
            if (!law && s.kind != Statement::definition && s.kind != Statement::equation)
                continue;
            const auto key = prefix + (law ? qualified_name(s.left->args[0]) : s.name);
            auto& out = graph[key];
            if (s.shared && s.kind == Statement::definition && qualified_name(s.value).starts_with("native."))
                direct.insert(key);

            for (const auto& word : module_reads(s))
                out.insert(prefix + word);
            const auto qualified = [&](const std::string& ref, const Span&) {
                if (auto pos = unit.aliases.find(ref); pos != unit.aliases.end())
                    out.insert(pos->second);
                else if (ref.starts_with("native."))
                    out.insert(ref);
            };
            references(s.left, qualified);
            references(s.right, qualified);
            references(s.value, qualified);
            references(s.body, qualified);
        }
    }
    std::map<std::string, StandardBinding> report;
    for (const auto& name : names) {
        const auto& member = *standard::lookup(name);
        const auto key = "$std/" + std::string(member.stem) + name.substr(name.rfind('.'));
        auto& row = report[name];
        row.direct = direct.contains(key);
        std::vector<std::string> pending{key};
        Edges seen;
        while (!pending.empty()) {
            auto word = std::move(pending.back());
            pending.pop_back();
            if (!seen.insert(word).second)
                continue;
            if (word.starts_with("native."))
                row.calls.insert(word);
            else if (auto i = graph.find(word); i != graph.end())
                pending.insert(pending.end(), i->second.begin(), i->second.end());
        }
    }
    return report;
}
std::vector<SourceUnit> edition_sources(const fs::path& standard) {
    std::set<std::string> roots;
    std::set<std::string_view> visited;
    for (const auto& [name, member] : hap::standard::catalog())
        if (visited.insert(member.stem).second)
            roots.emplace(name);
    return Resolver(standard).standard_sources(standard, roots);
}

std::vector<SourceUnit> resolve(const fs::path& source, const fs::path& standard, BuildSession* session) {
    if (session)
        return Resolver(standard, &session->sources).member(source, session->graph);
    return Resolver(standard).resolve(source);
}
std::vector<SourceUnit> resolve_document(const fs::path& source, const fs::path& standard, Query& sources,
                                         const Block& root, std::span<ModuleProbe> probes) {
    return Resolver(standard, &sources, &root, probes).resolve(source);
}
} // namespace hap::workspace

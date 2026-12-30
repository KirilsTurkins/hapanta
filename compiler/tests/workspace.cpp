#include "workspace/packages.hpp"
#include "workspace/plan.hpp"
#include "workspace/project.hpp"
#include "workspace/reachability.hpp"

#include <array>
#include <iostream>
#include <type_traits>

namespace {
namespace fs = std::filesystem;
using namespace hap;

static_assert(std::is_const_v<E::element_type>, "shared syntax must be immutable");

void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}

// This consumer links the workspace and syntax targets alone. Reading a
// package interface must not require lowering a single expression.
void resolve_unsaved(const fs::path& root, bool nested) {
    const auto app = root / (nested ? "clients/web/app" : "app");
    const auto api = root / (nested ? "domain/api" : "api");
    const auto entry = app / "entry.hap", helper = api / "maths.hap";
    const auto manifest = app / "package.hap";
    const auto packages = root / "workspace.hap";
    const auto alternate = app / "alternate.hap";
    workspace::Snapshot snapshot({
        {packages, nested ? R"(⟨members: "clients/web/app"‿"domain/api",
    development: [⟨member: "clients/web/app",
grants: ["analysis" ⋄ "clock"]⟩]⟩)"
                          : R"(⟨members: "app"‿"api",
    development: [⟨member: "app",
grants: ["analysis" ⋄ "clock"]⟩]⟩)"},
        {root.parent_path() / "workspace.hap", "invalid outer workspace"},
        {manifest, R"(⟨name: "alpha/app", exposes: ["entry"],
                         needs: ⟨calc: "alpha/api"⟩,
                         entry: "entry.Main"⟩)"},
        {api / "package.hap", R"(⟨name: "alpha/api",
                                     needs: ⟨⟩, exposes: ["maths"]⟩)"},
        {entry, "answer ← calc.maths.Double 21\n"},
        {alternate, "other ← calc.maths.Unused 42\n"},
        {helper, "multiplier ← 2\nDouble n ⇐ n × multiplier\nUnused n ⇐ n\n"},
        {api / "hidden.hap", "Secret n ⇐ n\n"},
    });
    require(path_from_utf8(utf8(root)) == root, "lost Unicode in file path conversion");
    workspace::Query query(snapshot);
    std::array probes{workspace::ModuleProbe{"calc", "maths", Span{utf8(entry)}},
                      workspace::ModuleProbe{"calc", "hidden", Span{utf8(entry)}}};
    const auto& tree = query.parsed(entry);
    const auto units = workspace::resolve_document(entry, root / "standard", query, tree, probes);
    require(units.size() == 2 && units[0].module == "alpha/api/maths" && units[1].module == "alpha/app/entry",
            "wrong import order");
    require(units[1].aliases.at("calc.maths.Double") == "alpha/api/maths.Double", "alias lost");
    require(probes[0].file == helper && probes[1].file.empty(), "module visibility ignored");
    const auto& original = query.parsed(helper);
    require(units[0].body.size() == 2 && units[0].body.front().name == "multiplier" && original.size() == 3 &&
                original[0].value && units[0].body.front().value == original[0].value,
            "pruning changed the cached interface or copied expression nodes");
    workspace::Query second(snapshot);
    const auto other =
        workspace::resolve_document(alternate, root / "standard", second, second.parsed(alternate), {});
    require(other.size() == 2 && other[0].body.size() == 1 && other[0].body.front().name == "Unused" &&
                &second.parsed(helper) == &original && original.size() == 3 &&
                !query.dependencies().contains(utf8(alternate)),
            "two roots did not prune the same cached module independently");
    require(query.dependencies().contains(utf8(packages)) &&
                query.dependencies().contains(utf8(api / "package.hap")) &&
                !query.dependencies().contains(utf8(api / "hidden.hap")),
            "wrong dependency provenance");
    require(!query.dependencies().contains(utf8(root.parent_path() / "workspace.hap")),
            "resolution escaped the nearest workspace");
    if (nested)
        require(query.dependencies().contains(utf8(app.parent_path() / "workspace.hap")) &&
                    query.dependencies().contains(utf8(root / "clients/workspace.hap")),
                "missing workspace probes not recorded");
    workspace::Query launch(snapshot);
    const auto alternate_case = workspace::entry_grants(app / "ENTRY.hap", launch);
#ifdef _WIN32
    require(alternate_case.size() == 2, "Windows entry lookup lost its case-insensitive match");
#else
    require(alternate_case.empty(), "grants leaked to a different case-sensitive filename");
#endif
    const auto grants = workspace::entry_grants(entry, launch);
    require(grants.size() == 2 && grants.at("analysis").file == utf8(packages) &&
                grants.at("analysis").column == 11,
            "grant declaration position lost");
    require(launch.dependencies().contains(utf8(manifest)) &&
                launch.dependencies().contains(utf8(packages)) &&
                !launch.dependencies().contains(utf8(root.parent_path() / "workspace.hap")),
            "launch settings depend on unrelated inputs");
    require(workspace::entry_grants(app / "other.hap", launch).empty(), "grants leaked to a sibling module");
}

void root_workspace(const fs::path& root) {
    const auto app = root / "main.hap";
    const auto service = root / "service";
    const auto member = service / "main.hap";
    workspace::Snapshot snapshot({
        {root / "workspace.hap", R"(⟨members: ["service"], development: ⟨grants: ["files"]⟩⟩)"},
        {root / "package.hap", R"(⟨name: "app/root",
            exposes: ["shared"], entry: "main.Main",
            needs: ⟨svc: "app/service"⟩⟩)"},
        {service / "package.hap", R"(⟨name: "app/service",
            exposes: ["api"], entry: "main.Main",
            needs: ⟨base: "app/root"⟩⟩)"},
        {app, "answer ← svc.api.Double 21\n"},
        {service / "api.hap", "Double n ⇐ n × 2\n"},
        {member, "answer ← base.shared.Increment 41\n"},
        {root / "shared.hap", "Increment n ⇐ n + 1\n"},
    });
    workspace::Query query(snapshot);
    const auto standard = root / "standard";
    auto from_root = workspace::resolve_document(app, standard, query, query.parsed(app), {});
    auto from_member = workspace::resolve_document(member, standard, query, query.parsed(member), {});
    require(from_root.front().module == "app/service/api", "root did not resolve its member");
    require(from_member.front().module == "app/root/shared", "member did not resolve its root");
    require(workspace::entry_grants(app, query).contains("files"), "root profile missing");
    require(workspace::project(root / "", true, &query).has(L"files"), "trailing separator hid root profile");
    require(workspace::project(service / "", true, &query).grants.empty(),
            "root profile escaped into a member");
    require(workspace::entry_grants(member, query).empty(), "root grants leaked into a member");
}

void lexical_reads() {
    const Source input{"names.hap", R"(base ← 9
shape ← ℤ
extra ← 4
project ← 20
payload ← 12
local ← 7
Run x ← x + extra
Step x ← x + base
Choose 0 ← base
Choose 1 ← Step base
Apply ⟨project: project, data: payload⟩ ⇐
    Run ← project
    local ← payload
    Run local
Scoped x ⇐
    Inner y ←
        Run ← x.fn
        Run y
    (Inner x.n) + Run x.n
Nested item ⇐
    Run n ←
        n = 0 : item
        Run n - 1
    Run 5
Typed local∷shape ⇐ Choose local
Tag data ⇐
    ⟨found: payload⟩ ↞ data
    payload
Before x ⇐
    base ← x + base
    base
)"};
    const auto full = parse(input);
    auto check = [&](std::string member, std::vector<std::string> wanted) {
        SourceUnit unit{full, "lib"};
        workspace::prune_import(unit, {"lib." + member});
        std::vector<std::string> retained;
        for (const auto& decl : unit.body)
            retained.push_back(decl.name);
        require(retained == wanted, "incorrect lexical dependency closure");
    };
    check("Apply", {"Apply"});
    check("Nested", {"Nested"});
    check("Tag", {"Tag"});
    check("Scoped", {"extra", "Run", "Scoped"});
    check("Before", {"base", "Before"});
    check("Typed", {"base", "shape", "Step", "Choose", "Choose", "Typed"});

    // A long backwards chain used to rescan every later declaration
    // for every earlier helper, including unrelated equations.
    std::string source = "x0 ← 1\n";
    for (unsigned n = 1; n < 1024; ++n)
        source += "x" + std::to_string(n) + " ← x" + std::to_string(n - 1) + "\n";
    source += "Ignore _ ← 1\nLast _ ⇐ x1023\n";
    SourceUnit chain{parse({"chain.hap", source}), "pkg"};
    workspace::prune_import(chain, {"pkg.Last"});
    require(chain.body.size() == 1025 && chain.body.front().name == "x0" && chain.body.back().name == "Last",
            "dependency walk lost an ancestor or retained a sibling");
}

void reject_invalid_member(const fs::path& root, const std::string& member) {
    const auto app = root / "app";
    const auto entry = app / "entry.hap";
    const auto packages = root / "workspace.hap";
    workspace::Snapshot snapshot({
        {packages, "⟨members: \"app\"‿\"" + member + "\"⟩"},
        {app / "package.hap", R"(⟨name: "app", exposes: [],
                                      needs: ⟨calc: "api"⟩⟩)"},
        {entry, "answer ← calc.maths.Double 21\n"},
    });
    workspace::Query query(snapshot);
    try {
        workspace::resolve_document(entry, root / "standard", query, query.parsed(entry), {});
    } catch (const Diagnostic& e) {
        require(e.where.file == utf8(packages) && e.message.starts_with("workspace member"),
                "invalid path was not diagnosed in the workspace manifest");
        return;
    }
    throw std::runtime_error("accepted invalid workspace member " + member);
}
void build_plan(const fs::path& root) {
    using namespace workspace;
    // Both aliases in the middle are legal. These packages can expose
    // separate modules without a source import cycle. Neither member should
    // be scheduled before the common dependency or after the consumer.
    Snapshot snapshot({
        {root / "workspace.hap",
         R"(⟨members: ["app" ⋄ "left" ⋄ "right" ⋄ "lib" ⋄ "another"], tasks: [
              ⟨name: "first", action: "check", packages: ["demo/app"]⟩ ⋄
              ⟨name: "second", action: "check", packages: ["demo/another"]⟩ ⋄
              ⟨name: "both", depends: ["first" ⋄ "second"]⟩
          ]⟩)"},
        {root / "app/package.hap", R"(⟨name: "demo/app", needs: ⟨peer: "demo/left"⟩⟩)"},
        {root / "left/package.hap", R"(⟨name: "demo/left", needs: ⟨other: "demo/right"⟩⟩)"},
        {root / "right/package.hap",
         R"(⟨name: "demo/right", needs: ⟨other: "demo/left", base: "demo/lib"⟩⟩)"},
        {root / "lib/package.hap", R"(⟨name: "demo/lib"⟩)"},
        {root / "another/package.hap", R"(⟨name: "demo/another", needs: ⟨base: "demo/lib"⟩⟩)"},
        {root / "app/tests.hap", "invalid until execution"},
        {root / "lib/tests.hap", "invalid until execution"},
    });
    Query query(snapshot);
    auto graph = dist::discover(root, &query);
    dist::Selection request;
    request.targets = {"check"};
    request.packages = {"demo/app"};
    const auto plan = dist::plan(graph, request, query);
    require(plan.size() == 4 && plan[0].package == "demo/lib" && plan[3].package == "demo/app",
            "wrong transitive package order");
    require(plan[1].needs == std::set<size_t>{0} && plan[2].needs == std::set<size_t>{0} &&
                plan[3].needs == std::set<size_t>{1, 2},
            "mutual aliases lost an external edge");
    request.targets = {"test"};
    const auto tests = dist::plan(graph, request, query);
    require(tests.size() == 2 && tests[0].package == "demo/lib" && tests[1].needs == std::set<size_t>{0},
            "an untested intermediate package dropped a test prerequisite");
    request.dependents = true;
    request.packages = {"demo/right"};
    require(dist::select_packages(graph, request).size() == 4, "reverse closure included a sibling");
    request.packages = {"demo/lib"};
    require(dist::select_packages(graph, request).size() == 5, "incomplete reverse closure");
    request = {};
    request.targets = {"both", "second"};
    const auto combined = dist::plan(graph, request, query);
    require(combined.size() == 5 && combined.front().tasks.size() == 2,
            "a shared package was scheduled more than once");
}

void verify_fanout() {
    using namespace workspace;
    constexpr size_t count = 256;
    dist::Workspace graph;
    for (size_t i = 0; i < count; ++i) {
        const auto name = "demo/p" + std::to_string(i);
        auto& package = graph.packages[name];
        package.name = name;
        package.tests = L"tests";
        if (i)
            package.needs["common"].name = "demo/p0";
    }
    Snapshot snapshot;
    Query query(snapshot);
    dist::Selection request;
    request.targets = {"verify"};
    const auto plan = dist::plan(graph, request, query);
    require(plan.size() == count * 3, "missing verification step");
    for (size_t phase = 0; phase < 3; ++phase) {
        const auto root = phase * count;
        std::set<size_t> leaves;
        if (phase)
            for (size_t id = root - count + 1; id < root; ++id)
                leaves.insert(id);
        require(plan[root].package == "demo/p0" && plan[root].needs == leaves,
                "verification started before all prerequisites finished");
        for (size_t i = root + 1; i < root + count; ++i)
            require(plan[i].needs == std::set<size_t>{root}, "redundant verification dependencies");
    }
    // Independent packages require an all-to-all transition between stages.
    // Each transition should cost two edges per package, not count squared.
    for (auto& [_, package] : graph.packages)
        package.needs.clear();
    const auto independent = dist::plan(graph, request, query);
    size_t barriers = 0, edges = 0;
    for (const auto& step : independent) {
        edges += step.needs.size();
        if (step.barrier()) {
            ++barriers;
            require(step.needs.size() == count, "barrier did not join the entire stage");
        }
    }
    require(independent.size() == count * 3 + 2 && barriers == 2 && edges == 4 * count,
            "independent verification stages require a linear schedule");
}
} // namespace

int main() try {
    const auto root = workspace::source_path(fs::current_path() / L"virtual workspace 🚀");
    require(!fs::exists(root), "test directory exists");
    lexical_reads();
    build_plan(root / "plan");
    verify_fanout();
    root_workspace(root / "application");
    resolve_unsaved(root, false);
    resolve_unsaved(root / "nested", true);
    for (auto member : {".", "..", "lib/./api", "../api", "lib/../api", "lib//api", "lib/", "/api", "C:/api",
                        "C:api", "lib\\\\api"})
        reject_invalid_member(root, member);
    require(!fs::exists(root), "resolution wrote a file");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

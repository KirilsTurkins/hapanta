#include "workspace/plan.hpp"

#include <algorithm>
#include <tuple>

namespace hap::workspace::dist {
namespace {
using Names = std::set<std::string>;
using Edges = std::map<std::string, Names>;
using Indices = std::set<size_t>;
using Groups = std::vector<Names>;

struct Dependencies {
    Edges needs, consumers;

    explicit Dependencies(const Workspace& graph) {
        for (const auto& [name, package] : graph.packages) {
            needs[name];
            consumers[name];
            for (const auto& [_, need] : package.needs)
                if (graph.packages.contains(need.name)) {
                    needs[name].insert(need.name);
                    consumers[need.name].insert(name);
                }
        }
    }

    static void include(Names& selected, const Edges& edges) {
        std::vector<std::string> pending(selected.begin(), selected.end());
        while (!pending.empty()) {
            const auto& adjacent = edges.at(pending.back());
            pending.pop_back();
            for (const auto& name : adjacent)
                if (selected.insert(name).second)
                    pending.push_back(name);
        }
    }

    Names select(const Selection& request) const {
        Names selected;
        if (request.packages.empty()) {
            for (const auto& [name, _] : needs)
                selected.insert(name);
            return selected;
        }
        for (const auto& name : request.packages) {
            if (!needs.contains(name))
                throw std::invalid_argument("unknown workspace package " + name);
            selected.insert(name);
        }
        // Take the reverse closure first. A dependency shared with an
        // unrelated consumer must not pull that consumer into the build.
        if (request.dependents)
            include(selected, consumers);
        include(selected, needs);
        return selected;
    }

    // Package aliases may refer to one another without forming a source
    // cycle. Schedule such peers as a group. The module resolver remains
    // responsible for rejecting actual source cycles. Both walks are iterative.
    Groups ordered() const {
        std::vector<std::string> finished;
        Names seen;
        for (const auto& [start, _] : needs) {
            std::vector<std::pair<std::string, bool>> pending{{start, false}};
            while (!pending.empty()) {
                auto [name, visited] = std::move(pending.back());
                pending.pop_back();
                if (visited)
                    finished.push_back(name);
                else if (seen.insert(name).second) {
                    pending.emplace_back(name, true);
                    for (const auto& other : needs.at(name))
                        pending.emplace_back(other, false);
                }
            }
        }
        Groups groups;
        while (!finished.empty()) {
            auto start = std::move(finished.back());
            finished.pop_back();
            if (!seen.erase(start))
                continue;
            auto& group = groups.emplace_back();
            std::vector<std::string> pending{start};
            while (!pending.empty()) {
                auto name = std::move(pending.back());
                pending.pop_back();
                group.insert(name);
                for (const auto& other : consumers.at(name))
                    if (seen.erase(other))
                        pending.push_back(other);
            }
        }
        std::ranges::reverse(groups);
        return groups;
    }
};

class Planner {
    const Workspace& graph;
    const Selection& selection;
    Query& sources;
    Dependencies edges;
    Groups groups;
    Names selected;
    std::map<std::string, Indices> complete;
    // A diamond in the recipe graph must not compile, publish or test the
    // same package twice. Explicit run tasks may have different arguments.
    using Key = std::tuple<std::string, std::string, std::string, std::string, std::string>;
    std::map<Key, size_t> index;
    std::vector<Step> steps;

    void connect(const Indices& roots, const Indices& leaves) {
        if (roots.empty() || leaves.empty())
            return;
        // Share one completion counter when two wide stages meet. Both
        // sides contain real steps, so barriers never refer to barriers.
        // Overlapping tasks need the individual self-edge check below.
        if (roots.size() > 1 && leaves.size() > 1 &&
            std::ranges::none_of(roots, [&](size_t i) { return leaves.contains(i); })) {
            const auto barrier = steps.size();
            steps.emplace_back().needs = leaves;
            for (const auto i : roots)
                steps[i].needs.insert(barrier);
            return;
        }
        for (const auto i : roots)
            for (const auto parent : leaves)
                if (parent != i)
                    steps[i].needs.insert(parent);
    }

    size_t add(const std::string& name, const Task& task, const std::string& package, const Indices& needs) {
        const auto& profile = task.profile.empty() ? selection.profile : task.profile;
        Key key{task.action, package, profile, task.version, task.action == "run" ? name : ""};
        const auto [it, fresh] = index.emplace(key, steps.size());
        if (fresh)
            steps.push_back({task.action, package, profile, task.version, task.id, task.arguments, {}, {}});
        auto& step = steps[it->second];
        if (step.id != task.id)
            throw std::invalid_argument("conflicting pack tasks for " + package);
        step.tasks.push_back(name);
        for (const auto prerequisite : needs)
            if (prerequisite != it->second)
                step.needs.insert(prerequisite);
        return it->second;
    }

    Indices expand(const std::string& name, const Task& task, const Indices& before) {
        const auto& action = task.action;
        if (action.empty())
            return before;
        Names members = selected;
        const bool exact = action == "library" || action == "pack" || action == "run";
        if (!task.packages.empty()) {
            if (!selection.packages.empty())
                throw std::invalid_argument("task " + name + " declares its own packages. Omit --package");
            members = Names(task.packages.begin(), task.packages.end());
            if (!exact)
                Dependencies::include(members, edges.needs);
        }
        Indices result, roots;
        std::map<std::string, Indices> frontier;
        for (const auto& group : groups) {
            Indices parents;
            for (const auto& member : group)
                for (const auto& need : edges.needs.at(member))
                    if (const auto it = frontier.find(need); it != frontier.end())
                        parents.insert(it->second.begin(), it->second.end());
            Indices current;
            for (const auto& member : group) {
                if (!members.contains(member))
                    continue;
                const auto& package = graph.packages.at(member);
                if (action == "test" && package.tests.empty() &&
                    !sources.exists(package.directory / "tests.hap"))
                    continue;
                current.insert(add(name, task, member, parents));
            }
            if (!current.empty()) {
                if (parents.empty() && !before.empty())
                    roots.insert(current.begin(), current.end());
                for (const auto parent : parents)
                    result.erase(parent);
                result.insert(current.begin(), current.end());
            }
            for (const auto& member : group)
                frontier[member] = current.empty() ? parents : current;
        }
        if (result.empty() && action == "test" && name != "test")
            throw std::invalid_argument("no test modules in workspace task " + name);
        connect(roots, before);
        return result;
    }

    void after(const std::string& task, const Indices& prerequisites) {
        // A stage needs a gate only at its roots. A shared library can
        // otherwise make every application wait on every previous leaf
        // directly, even though all of them already wait on the library.
        auto member = [&](const Step& step) {
            return std::ranges::find(step.tasks, task) != step.tasks.end();
        };
        Indices roots;
        for (size_t i = 0; i < steps.size(); ++i) {
            const auto& step = steps[i];
            if (!member(step) ||
                std::ranges::any_of(step.needs, [&](size_t parent) { return member(steps[parent]); }))
                continue;
            roots.insert(i);
        }
        connect(roots, prerequisites);
    }

    const Indices& target(const std::string& name) {
        if (const auto it = complete.find(name); it != complete.end())
            return it->second;
        if (name == "verify") {
            // A verification build should never replace a good executable
            // when checks or tests failed. No tests is fine for a new project.
            const auto& checked = target("check");
            const auto& tested = target("test");
            const auto& built = target("build");
            after("test", checked);
            after("build", tested.empty() ? checked : tested);
            return complete.emplace(name, built).first->second;
        }
        Task task;
        if (builtin_task(name))
            task.action = name;
        else if (const auto item = graph.tasks.find(name); item != graph.tasks.end())
            task = item->second;
        else
            throw std::invalid_argument("unknown workspace target " + name + ". Use hapanta build --list");
        Indices before;
        for (const auto& prerequisite : task.depends) {
            const auto& parents = target(prerequisite);
            if (parents.empty() && prerequisite == "test")
                throw std::invalid_argument("no test modules in this workspace");
            before.insert(parents.begin(), parents.end());
        }
        return complete.emplace(name, expand(name, task, before)).first->second;
    }

  public:
    Planner(const Workspace& graph, const Selection& selection, Query& sources)
        : graph(graph), selection(selection), sources(sources), edges(graph), groups(edges.ordered()),
          selected(edges.select(selection)) {}

    std::vector<Step> finish() {
        for (const auto& name : selection.targets)
            if (target(name).empty() && name == "test")
                throw std::invalid_argument("no test modules in this workspace");

        // Merging common work can add prerequisites to earlier nodes. Sort
        // once after expansion and reject incompatible ordering constraints.
        std::vector<std::vector<size_t>> children(steps.size());
        std::vector<size_t> waiting(steps.size()), position(steps.size());
        Indices ready;
        for (size_t i = 0; i < steps.size(); ++i) {
            for (const auto parent : steps[i].needs)
                children[parent].push_back(i);
            waiting[i] = steps[i].needs.size();
            if (!waiting[i])
                ready.insert(i);
        }
        std::vector<Step> result;
        result.reserve(steps.size());
        while (!ready.empty()) {
            const auto i = *ready.begin();
            ready.erase(ready.begin());
            position[i] = result.size();
            auto& step = result.emplace_back(std::move(steps[i]));
            Indices parents;
            for (const auto parent : step.needs)
                parents.insert(position[parent]);
            step.needs.swap(parents);
            for (const auto child : children[i])
                if (--waiting[child] == 0)
                    ready.insert(child);
        }
        if (result.size() != steps.size())
            throw std::invalid_argument("cycle after combining workspace tasks for the same packages");
        return result;
    }
};
} // namespace

std::set<std::string> select_packages(const Workspace& graph, const Selection& selection) {
    return Dependencies(graph).select(selection);
}
std::vector<Step> plan(const Workspace& graph, const Selection& selection, Query& sources) {
    graph.check_needs();
    if (!builtin_profile(selection.profile) && !graph.profiles.contains(selection.profile))
        throw std::invalid_argument("unknown build profile " + selection.profile);
    return Planner(graph, selection, sources).finish();
}
} // namespace hap::workspace::dist

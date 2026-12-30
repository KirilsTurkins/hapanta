#include "driver/workspace/command.hpp"

#include "artifact/json.hpp"
#include "driver/library_json.hpp"
#include "common/unicode.hpp"

#include <algorithm>
#include <iostream>

namespace hap::driver::workspaces {
namespace {
using json::Fields;

// Expand a shared barrier only while writing the current row. A report
// describes package steps, independent of how the scheduler joins them.
std::vector<size_t> predecessors(const std::vector<Work>& work, const dist::Step& step) {
    std::vector<size_t> ids;
    bool expanded = false;
    for (const auto i : step.needs) {
        const auto& parent = work[i];
        if (parent.step.barrier()) {
            expanded = true;
            ids.reserve(ids.size() + parent.step.needs.size());
            for (const auto j : parent.step.needs)
                ids.push_back(work[j].number);
        } else
            ids.push_back(parent.number);
    }
    if (expanded && step.needs.size() > 1) {
        std::ranges::sort(ids);
        ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    }
    return ids;
}

void print_needs(std::ostream& out, const std::vector<size_t>& ids) {
    for (size_t first = 0; first < ids.size();) {
        auto last = first;
        while (last + 1 < ids.size() && ids[last + 1] == ids[last] + 1)
            ++last;
        out << ' ' << ids[first];
        if (last > first)
            out << (last == first + 1 ? ' ' : '-') << ids[last];
        first = last + 1;
    }
}

std::string printable(std::string_view text) {
    // System diagnostics and bounded child output need not end on a UTF-8
    // boundary. A malformed sequence must not corrupt the entire JSON report.
    std::string result;
    size_t i = 0, start = 0;
    while (i < text.size()) {
        if (scalar_at(text, i) < 0) {
            result.append(text.substr(start, i - start)).append("\xef\xbf\xbd");
            start = ++i;
        }
    }
    result.append(text.substr(start));
    return result;
}
} // namespace

int list(const dist::Workspace& graph, bool json) {
    auto tasks = graph.tasks;
    for (const auto* name : {"build", "check", "test"})
        tasks[name].action = name;
    tasks["verify"].depends = {"check", "test", "build"};
    tasks["build"].description = "Build applications and reuse unchanged outputs.";
    tasks["check"].description = "Check source and exposed library interfaces.";
    tasks["test"].description = "Run the workspace tests.";
    tasks["verify"].description = "Check, run tests and build if they pass.";
    auto profiles = graph.profiles;
    for (const auto* name : {"release", "dev", "debug"})
        profiles[name].base = name;
    if (json) {
        std::cout << '{';
        Fields root(std::cout);
        root.count("schema", 1);
        root.flag("ok", true);
        root.text("workspace", utf8(graph.file));
        library_json::workflows(root, tasks, profiles, "targets");
        std::cout << "}\n";
    } else {
        std::cout << "Workspace " << utf8(graph.file) << "\nTargets\n";
        for (const auto& [name, task] : tasks) {
            std::cout << "  " << name;
            if (!task.action.empty() && task.action != name)
                std::cout << "  " << task.action;
            for (const auto& package : task.packages)
                std::cout << "  " << package;
            if (!task.id.empty())
                std::cout << "  " << task.id;
            if (!task.version.empty())
                std::cout << "  " << task.version;
            if (!task.profile.empty())
                std::cout << "  [" << task.profile << ']';
            if (!task.depends.empty()) {
                std::cout << "  after";
                for (const auto& dependency : task.depends)
                    std::cout << ' ' << dependency;
            }
            if (task.requires_run)
                std::cout << "  (requires --allow-run)";
            std::cout << '\n';
            if (!task.description.empty())
                std::cout << "    " << task.description << '\n';
        }
        std::cout << "Profiles\n";
        for (const auto& [name, profile] : profiles) {
            std::cout << "  " << name;
            if (name != profile.base)
                std::cout << "  based on " << profile.base;
            if (profile.base == "debug")
                std::cout << "  unoptimized with application checkpoints";
            else
                std::cout << (profile.base == "dev" ? "  unoptimized" : "  optimized");
            std::cout << "  CPU " << profile.cpu << '\n';
        }
    }
    return std::cout ? 0 : 1;
}

void progress(const dist::Workspace& graph, const std::vector<Work>& work, size_t index, bool plan) {
    const auto& item = work[index];
    const auto& step = item.step;
    if (step.barrier())
        return;
    auto& out = item.code ? std::cerr : std::cout;
    out << '[' << item.number << '/' << work.back().number << "] " << step.action << ' ' << step.package
        << "  " << step.profile << "  " << item.status;
    if (plan && !step.needs.empty()) {
        out << "  after";
        print_needs(out, predecessors(work, step));
    }
    if (!item.reason.empty() && item.reason != "always run")
        out << "  " << item.reason;
    if (!plan && item.status != "skipped")
        out << "  " << item.milliseconds << " ms";
    out << '\n';
    if (!item.output.empty() && (plan || item.status != "done"))
        out << "  " << utf8(item.output) << '\n';
    if (plan && !step.id.empty())
        out << "  application " << step.id << ' ' << step.version << '\n';
    if (plan && step.action == "run") {
        out << "  working directory " << utf8(graph.file.parent_path()) << '\n';
        for (const auto& grant : item.grants)
            out << "  grant " << grant << '\n';
        for (const auto& argument : item.arguments) {
            out << "  arg ";
            quote_json(out, argument);
            out << '\n';
        }
    }
    out << item.log;
    if (!item.log.empty() && item.log.back() != '\n')
        out << '\n';
    if (!item.error.empty())
        out << "hapanta: " << item.error << '\n';
    out.flush();
}

int report(const dist::Workspace& graph, const Options& options, const std::vector<Work>& work,
           uint64_t milliseconds) {
    int code = 0;
    std::set<std::string> packages;
    std::map<std::string, size_t> counts;
    std::vector<const Work*> visible;
    for (const auto& item : work) {
        if (item.step.barrier())
            continue;
        if (options.json)
            visible.push_back(&item);
        if (!code && item.code)
            code = item.code;
        packages.insert(item.step.package);
        ++counts[item.status];
    }
    if (options.json) {
        std::cout << '{';
        Fields root(std::cout);
        root.count("schema", 1);
        root.flag("ok", !code);
        root.text("workspace", utf8(graph.file));
        root.list("targets", options.selection.targets, quote_json);
        root.flag("plan", options.plan);
        root.count("jobs", options.jobs);
        if (!options.plan)
            root.count("milliseconds", milliseconds);
        root.object("counts", [&](Fields& fields) {
            for (const auto& [state, count] : counts)
                fields.count(state, count);
        });
        root.records("steps", visible, [&](Fields& row, const Work* entry) {
            const auto& item = *entry;
            const auto& step = item.step;
            row.count("id", item.number);
            row.text("action", step.action);
            row.text("package", step.package);
            row.text("profile", step.profile);
            row.list("tasks", step.tasks, quote_json);
            row.list("needs", predecessors(work, step), [](std::ostream& out, size_t id) { out << id; });
            row.text("status", item.status);
            row.text("reason", item.reason);
            if (!step.version.empty())
                row.text("version", step.version);
            if (!step.id.empty())
                row.text("application", step.id);
            if (step.action == "run") {
                row.flag("requiresAllowRun", true);
                row.list("grants", item.grants, quote_json);
                row.text("directory", utf8(graph.file.parent_path()));
                row.list("args", item.arguments, quote_json);
            }
            if (!item.output.empty())
                row.text("output", utf8(item.output));
            if (!options.plan) {
                row.count("milliseconds", item.milliseconds);
                if (item.status != "skipped")
                    row.count("exitCode", static_cast<unsigned>(item.code));
            }
            if (!item.log.empty())
                row.text("log", printable(item.log));
            if (!item.error.empty())
                row.text("error", printable(item.error));
            if (item.diagnostic)
                library_json::diagnostic(row, *item.diagnostic);
        });
        std::cout << "}\n";
    } else {
        if (options.plan || options.clean)
            for (size_t i = 0; i < work.size(); ++i)
                progress(graph, work, i, options.plan);
        std::cout << "Workspace " << utf8(graph.file) << "  " << packages.size() << " packages";
        for (const auto& [state, count] : counts)
            std::cout << "  " << count << ' ' << state;
        if (!options.plan)
            std::cout << "  " << milliseconds << " ms";
        std::cout << '\n';
    }
    return std::cout ? code : 1;
}
} // namespace hap::driver::workspaces

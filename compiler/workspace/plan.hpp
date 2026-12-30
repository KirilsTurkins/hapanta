#pragma once

#include "workspace/dependencies.hpp"

namespace hap::workspace::dist {
struct Selection {
    std::vector<std::string> targets, packages;
    std::string profile = "release";
    bool dependents = false;
};
struct Step {
    std::string action, package, profile, version, id;
    std::vector<std::string> arguments, tasks;
    // Indices into the same plan. All prerequisites precede their consumers.
    std::set<size_t> needs;
    // Internal synchronization only. A barrier joins the completed leaves
    // of one stage before several independent roots of another can start.
    bool barrier() const {
        return action.empty();
    }
    bool operator==(const Step&) const = default;
};

std::set<std::string> select_packages(const Workspace&, const Selection&);
std::vector<Step> plan(const Workspace&, const Selection&, Query&);
} // namespace hap::workspace::dist

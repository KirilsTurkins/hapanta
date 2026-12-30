#pragma once

#include "workspace/manifest.hpp"

namespace hap::workspace::dist {
struct Workspace;

// Tasks describe intent only. Discovering a workspace must never launch a
// tool, create an output directory or consult the host's command search path.
struct Task {
    std::string action;
    std::vector<std::string> depends, packages;
    std::string profile, version, id;
    std::vector<std::string> arguments;
    bool requires_run = false;
    std::string description;
};
struct Profile {
    std::string base = "release";
    std::string cpu = "native";
};
using Tasks = std::map<std::string, Task, std::less<>>;
using Profiles = std::map<std::string, Profile, std::less<>>;
bool builtin_task(std::string_view name);
bool builtin_profile(std::string_view name);
void read_tasks(Workspace&, const E& record);
} // namespace hap::workspace::dist

#pragma once

#include "workspace/plan.hpp"

#include <optional>

namespace hap::driver::workspaces {
namespace fs = std::filesystem;
namespace dist = workspace::dist;
using Package = workspace::manifest::Package;
struct Options {
    dist::Selection selection;
    std::vector<std::string> run_arguments, run_grants;
    unsigned jobs = 1;
    bool plan = false, json = false, list = false, force = false;
    bool clean = false, optimize = true, keep_going = false, allow_run = false;
};
struct Work {
    dist::Step step;
    // One-based public number. Synchronization barriers have no number.
    size_t number = 0;
    fs::path output, receipt;
    std::vector<std::string> grants, explicit_grants, arguments;
    std::string status, reason, log, error;
    std::optional<Diagnostic> diagnostic;
    int code = 0;
    uint64_t milliseconds = 0;
};

int execute(const fs::path& directory, const Options&);
void progress(const dist::Workspace&, const std::vector<Work>&, size_t index, bool plan);
int report(const dist::Workspace&, const Options&, const std::vector<Work>&, uint64_t milliseconds);
int list(const dist::Workspace&, bool json);
} // namespace hap::driver::workspaces

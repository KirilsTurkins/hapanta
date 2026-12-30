#pragma once

#include "driver/workspace/command.hpp"
#include "workspace/session.hpp"

#include <mutex>

namespace hap::driver::workspaces {
struct Fingerprint {
    artifact::Digest settings{}, sources{}, resources{}, compiler{}, runtime{};
};
// Logical package identities and module stems only. Package manifests are
// implicit inputs. An empty inventory disables reuse for redirected sources.
using Inventory = std::map<std::string, std::set<std::string>>;
struct Receipt {
    Fingerprint inputs;
    artifact::Digest output{};
    std::string support;
    Inventory inventory;
};

// Hash the installed tools once per invocation. The host receipt and support
// image are only required for a native executable, never for a portable pack.
class Cache {
    std::once_flag compiler_once, host_once;
    artifact::Digest compiler{}, host{};
    std::mutex access;
    std::map<std::string, artifact::Digest> support_files;
    std::map<std::string, artifact::Digest> source_files;

  public:
    artifact::Digest toolchain();
    artifact::Digest runtime(const std::string& support);
    std::optional<artifact::Digest> sources(workspace::BuildSession&, const Inventory&);
};

Inventory observed(const workspace::BuildSession&);
void destinations(const fs::path& root, const Package&, Work&);
void validate_outputs(const fs::path& root, const std::vector<Work>&, bool force);
void prepare_output(const fs::path& root, const Work&);
std::optional<Receipt> previous(const fs::path& root, const Work&, bool force);
void record(const fs::path& root, const Work&, const Receipt&);
std::string change(const Fingerprint& before, const Fingerprint& after);
std::vector<Work> clean(const dist::Workspace&, const Options&);
void perform(workspace::BuildSession&, Cache&, const Options&, Work&);
} // namespace hap::driver::workspaces

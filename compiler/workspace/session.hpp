#pragma once

#include "workspace/dependencies.hpp"

namespace hap::workspace {
// The same package boundaries apply to individual builds, aggregate
// targets and source inspections. Each resolver prunes its own imports.
struct PackageGraph {
    const dist::Workspace local;
    const dist::Installation external;
    explicit PackageGraph(const std::filesystem::path& directory, Query* sources = nullptr)
        : local(dist::discover(directory, sources)), external(dist::installed(local, sources)) {}
};

// One command owns one workspace graph, verified installation and source
// snapshot. Resolvers copy syntax for each root before pruning imports.
// Each target collects its own input names, even on a snapshot hit.
class BuildSession {
    std::shared_ptr<Snapshot> storage;

  public:
    Query sources;

  private:
    std::shared_ptr<const PackageGraph> view;
    BuildSession(std::shared_ptr<Snapshot> inputs, std::shared_ptr<const PackageGraph> packages)
        : storage(std::move(inputs)), sources(*storage), view(std::move(packages)), graph(*view) {}

  public:
    const PackageGraph& graph;

    explicit BuildSession(const std::filesystem::path& directory)
        : storage(std::make_shared<Snapshot>()), sources(*storage),
          view(std::make_shared<const PackageGraph>(directory, &sources)), graph(*view) {}
    BuildSession target() const {
        return BuildSession(storage, view);
    }
    BuildSession(const BuildSession&) = delete;
    BuildSession& operator=(const BuildSession&) = delete;
};
} // namespace hap::workspace

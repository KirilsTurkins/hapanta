#include "workspace/session.hpp"

namespace hap::workspace {
std::shared_ptr<const PackageGraph> Query::packages(const std::filesystem::path& directory) {
    const std::lock_guard lock(snapshot.access);
    auto entry = source_path(directory);
    if (const auto owner = dist::cache_workspace(entry); !owner.empty())
        entry = owner;
    if (!snapshot.graph || !snapshot.graph->local.covers(entry)) {
        // A separate query keeps the first root's source imports and
        // completion probes out of subsequent dependency lists.
        Query inputs(snapshot);
        try {
            snapshot.graph = std::make_shared<const PackageGraph>(entry, &inputs);
        } catch (...) {
            // Missing manifests, lock files and archives must also
            // invalidate an IDE diagnostic when the user restores them.
            paths.merge(inputs.paths);
            throw;
        }
        snapshot.graph_inputs = std::move(inputs.paths);
    }
    paths.insert(snapshot.graph_inputs.begin(), snapshot.graph_inputs.end());
    return snapshot.graph;
}
} // namespace hap::workspace

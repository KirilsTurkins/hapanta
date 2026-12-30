#pragma once

#include "syntax/tree.hpp"

#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>

namespace hap::workspace {
struct PackageGraph;
struct PathOrder {
    bool operator()(const std::filesystem::path&, const std::filesystem::path&) const;
};
using Overlays = std::map<std::filesystem::path, std::string, PathOrder>;
std::filesystem::path source_path(const std::filesystem::path&);

// Shared inputs for a batch of inspections. Text, strict dependency
// parses and unsuccessful file probes are kept until the snapshot dies.
class Snapshot {
    // Sources and strict parse trees are immutable after their first lookup.
    // Concurrent workspace targets share them, but never a pruned tree.
    std::recursive_mutex access;
    struct File {
        bool present;
        std::optional<Source> source;
        std::optional<Block> syntax;
    };
    using Files = std::map<std::filesystem::path, File, PathOrder>;
    Files files;
    // Keep at most one restored workspace, even in a batch that opens files
    // from many unrelated projects. Record only the graph's own probes.
    std::shared_ptr<const PackageGraph> graph;
    std::set<std::string> graph_inputs;
    friend class Query;

  public:
    explicit Snapshot(Overlays open = {});
};

// One query per root. Reading a cached file still records a dependency
// for this root, without adding dependencies from other inspections.
class Query {
    Snapshot& snapshot;
    std::set<std::string> paths;
    bool redirected = false;
    Snapshot::Files::iterator lookup(const std::filesystem::path& path);

  public:
    explicit Query(Snapshot& storage) : snapshot(storage) {}
    std::shared_ptr<const PackageGraph> packages(const std::filesystem::path& directory);
    bool exists(const std::filesystem::path&);
    const Source& source(const std::filesystem::path&);
    const Block& parsed(const std::filesystem::path&);
    const std::set<std::string>& dependencies() const {
        return paths;
    }
    bool has_redirects() const {
        return redirected;
    }
};

// Read strictly parsed syntax from the active snapshot, or directly from
// disk for a compile with no open overlays.
Block parse_file(const std::filesystem::path& path, Query* snapshot);
} // namespace hap::workspace

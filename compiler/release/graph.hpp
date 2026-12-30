#pragma once

#include "artifact/bytes.hpp"
#include "hir/program.hpp"

namespace hap::release {
struct Dependency {
    std::string module, version;
    artifact::Digest identity;
    bool operator==(const Dependency&) const = default;
};
using Lock = std::vector<Dependency>;

std::string family(const Stmt& statement);
artifact::Digest fingerprint(const Stmt& statement);
artifact::Bytes encode(const hir::Program& program, Lock& lock);
hir::Unchecked decode(artifact::View graph, const Lock& lock);
} // namespace hap::release

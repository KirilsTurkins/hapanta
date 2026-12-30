#pragma once

#include "artifact/trust.hpp"
#include "release/graph.hpp"

#include <set>

namespace hap::release {
inline constexpr uint32_t format = 2;
inline constexpr uint32_t graph_revision = 3;
inline constexpr uint32_t provider_contract = 1;
inline constexpr uint32_t language = HAPANTA_LANGUAGE_REVISION;
inline constexpr std::string_view producer = "Hapanta " HAPANTA_VERSION;

// Section limits also bound how much a publisher can read from disk.
inline constexpr size_t max_resources = 128 * 1024 * 1024;
inline constexpr size_t max_notice = 4 * 1024 * 1024;

using Names = std::set<std::string>;
using Fields = std::map<std::string, std::string>;

struct Manifest {
    std::string id;
    std::string version = "1";
    Names required, optional;
    Fields resources;
    std::string notice;
    bool outbox = false;
};

struct Application {
    Manifest manifest;
    Lock lock;
    hir::Program graph;
    artifact::Digest identity;
    artifact::Signer publisher;
    // The local caller supplies all grant values. No role outside the
    // declaration is eligible, even if a local policy would grant it.
    void approve(const Fields& grants) const;
    // Derived from verified native operation identities, including calls
    // inside callbacks, never from publisher-supplied dependency hints.
    Names external_dependencies() const;
};

enum class Trust { publisher, development };

artifact::Bytes pack(const hir::Program&, const Manifest&, std::string_view certificate);
Application open(artifact::View file, Trust trust);
} // namespace hap::release

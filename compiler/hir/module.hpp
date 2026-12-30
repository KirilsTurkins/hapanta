#pragma once

#include "hir/terms.hpp"

#include <map>

namespace hap::hir {
struct ModuleId {
    uint32_t index{};
    bool operator==(const ModuleId&) const = default;
};
struct Export {
    ModuleId owner;
    std::string member;
    bool operator==(const Export&) const = default;
};

// Imports are closed edges into an earlier module. File names, workspace
// paths, package searches and the publisher's filesystem are absent.
struct Module {
    Block body;
    std::string module;
    std::map<std::string, Export, std::less<>> imports;
    std::string version; // Empty for workspace and standard modules.
    bool standard() const {
        return module.starts_with("$std/") || module.starts_with("$internal/");
    }
};
using Modules = std::vector<Module>;

struct SlotId {
    uint32_t value{};
    bool operator==(const SlotId&) const = default;
};
// The scope is identified by its equation or lambda site. The entry
// frame has no owner. Multiple overloads declare the same slot.
enum class Edge : uint8_t { declare, read, capture, self, contract, axis, extent };
struct Link {
    Edge edge{};
    SiteId at;
    SiteId scope;
    SlotId slot;
    bool operator==(const Link&) const = default;
};
// Derived once from validated binding events. The same slot may be
// visible through both a local and an exported key. These tables are
// rebuilt on admission and are never trusted from the wire.
struct Access {
    struct Key {
        std::string local, qualified;
    };
    struct Read {
        SlotId target;
        bool imported{};
    };
    // Most sites declare one slot. A lambda can declare both operands
    // and a parameter using a named form can introduce several extents.
    std::vector<SlotId> primary;
    std::map<uint32_t, std::vector<SlotId>> additional;
    std::vector<Key> keys;
    std::vector<Read> reads;
    void record(SiteId at, SlotId target, const std::string& key);
    void declare(SiteId at, SlotId target, const std::string& name);
    SlotId declaration(SiteId at, std::string_view name) const;
    const Read* lookup(SiteId at) const;
    const std::string& key(const Read&) const;
};
struct Bindings {
    std::vector<Link> links;
    uint32_t slots{};
    bool operator==(const Bindings&) const = default;
};
} // namespace hap::hir

#include "common/standard.hpp"

#include <span>
#include <stdexcept>
#include <vector>

namespace hap::standard {
namespace {
// Keep the public and private registries as plain constant data. An
// aggregate entry needs no map-node constructor or static initializer.
struct Entry {
    std::string_view name;
    Member member;
};
constexpr Entry members[]{
#define HAP_STANDARD(path, m, n, s, v, o, a) {#path "." #n, {"std_" #m "_" #n, Signature::s, v, o, a, #m}},
#include "common/standard.def"
#undef HAP_STANDARD
};
constexpr Entry providers[]{
#define HAP_PROVIDER(m, n, s) {"native." #m "." #n, {"std_" #m "_" #n, Signature::s, "", "runtime", "", #m}},
#include "common/providers.def"
#undef HAP_PROVIDER
};
Catalog index(std::span<const Entry> source) {
    Catalog entries;
    for (const auto& entry : source)
        if (!entries.try_emplace(entry.name, entry.member).second)
            throw std::logic_error("duplicate standard declaration " + std::string(entry.name));
    return entries;
}

// Derive the module indexes from the same immutable member records.
// The names and stems refer to string literals in the generated table.
struct ModuleIndex {
    Modules paths;
    std::map<std::string_view, std::vector<std::string_view>> children;
    std::map<std::string_view, const Module*> files;

    ModuleIndex() {
        for (const auto& entry : members) {
            const auto path = entry.name.substr(0, entry.name.rfind('.'));
            const auto& m = entry.member;
            auto [it, first] = paths.try_emplace(path, Module{path, m.stem, m.owner});
            auto& current = it->second;
            if (current.owner != m.owner || current.stem != m.stem ||
                (first && !files.emplace(m.stem, &current).second))
                throw std::logic_error("inconsistent standard module " + std::string(path));
            ++current.members;
        }
        // Full names sort a parent and all of its children together.
        // Include roots such as std.formats which have no members of their own.
        auto& roots = children["std"];
        for (const auto& [name, _] : paths) {
            const auto dot = name.find('.', 4);
            const auto family = name.substr(0, dot);
            if (roots.empty() || roots.back() != family)
                roots.push_back(family);
            if (dot != name.npos)
                children[family].push_back(name);
        }
    }
};
const ModuleIndex& module_index() {
    static const ModuleIndex value;
    return value;
}
} // namespace

const Modules& modules() {
    return module_index().paths;
}
const Module* module(std::string_view name) {
    auto it = modules().find(name);
    return it == modules().end() ? nullptr : &it->second;
}
const Module* source_module(std::string_view stem) {
    const auto& files = module_index().files;
    auto it = files.find(stem);
    return it == files.end() ? nullptr : it->second;
}
std::span<const std::string_view> children(std::string_view name) {
    const auto& groups = module_index().children;
    if (const auto it = groups.find(name); it != groups.end())
        return it->second;
    return {};
}

// Suggestions run only on a failed lookup. Resolve by the installed
// source stem, and offer a path only if that exact member is public.
std::string path_hint(std::string_view name) {
    if (!name.starts_with("std."))
        return {};
    if (!children(name).empty() && !module(name))
        return ". Browse its modules with hapanta standard --modules " + std::string(name);
    const auto dot = name.find('.', 4);
    const auto root = name.substr(0, dot);
    if (!module(root) && children(root).empty()) {
        if (const auto* path = source_module(root.substr(4))) {
            auto suggestion = std::string(path->name);
            if (dot == name.npos)
                return ". Use " + suggestion;
            suggestion.append(name.substr(dot));
            if (lookup(suggestion))
                return ". Use " + suggestion;
        }
    }
    const auto parent = name.substr(0, name.rfind('.'));
    if (module(parent))
        return ". List members with hapanta standard " + std::string(parent);
    if (parent != "std" && !children(parent).empty())
        return ". Browse its modules with hapanta standard --modules " + std::string(parent);
    return {};
}

std::string adapter_name(std::string_view native) {
    if (!native.starts_with("native."))
        return {};
    native.remove_prefix(7);
    const auto dot = native.find('.');
    if (dot == native.npos)
        return {};
    auto source = source_module(native.substr(0, dot));
    return source ? std::string(source->name).append(native.substr(dot)) : std::string{};
}

const Catalog& catalog() {
    static const auto entries = index(members);
    return entries;
}
const Member* provider(std::string_view name) {
    static const auto entries = index(providers);
    auto it = entries.find(name);
    return it == entries.end() ? nullptr : &it->second;
}
} // namespace hap::standard

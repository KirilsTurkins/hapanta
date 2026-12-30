#include "driver/workspace/cache.hpp"

#include "driver/process.hpp"
#include "machine/local.hpp"
#include "workspace/library.hpp"
#ifdef _WIN32
#include "link/native.hpp"
#include "link/profiles.hpp"
#endif

#include <algorithm>

namespace hap::driver::workspaces {
using namespace artifact;

Digest Cache::toolchain() {
    // Includes the compiler's edition and, on Windows, the pinned support
    // archive hashes. A reinstall under the same version must invalidate too.
    std::call_once(compiler_once, [&] { compiler = sha256(read(compiler_image())); });
    return compiler;
}

Digest Cache::runtime(const std::string& support) {
    std::call_once(host_once, [&] {
#ifdef _WIN32
        const machine::LocalMachine local(tools() / "hapanta.local", machine::Ceiling::native);
#else
        const auto local = machine::LocalMachine::provision();
#endif
        const auto target = local.target();
        Writer bytes;
        bytes.u64(target.affinity);
        bytes.u32(target.host_features);
        bytes.u32(target.l1_data_bytes);
        bytes.u32(target.l2_bytes);
        bytes.u32(target.l3_bytes);
        bytes.blob(target.receipt);
#ifndef _WIN32
        bytes.raw(sha256(read(tools() / "libhap_core.a")));
        bytes.raw(sha256(read(tools() / "libhap_shapes.a")));
        // The configured system driver (e.g. /usr/bin/c++) can be an
        // alternatives symlink. Fingerprint its target, keeping artifact
        // reads strict for project outputs and the bundled archives.
        bytes.raw(sha256(read(fs::canonical(HAP_LINK_DRIVER))));
#endif
        local.check_domain();
        host = sha256(bytes.data());
    });
#ifdef _WIN32
    // A previous receipt is untrusted. Only a built-in profile can select a
    // path, and the linker authenticates that profile when it builds.
    using namespace linker::profile;
    if (std::ranges::find(profiles, support, &Profile::name) == std::end(profiles))
        throw std::invalid_argument("invalid build support profile. Rebuild with --force");
    const std::lock_guard lock(access);
    if (const auto i = support_files.find(support); i != support_files.end())
        return i->second;
    Writer bytes;
    bytes.raw(host);
    bytes.raw(sha256(read(tools() / linker::filename(support))));
    return support_files.emplace(support, sha256(bytes.data())).first->second;
#else
    (void)support;
    return host;
#endif
}

Inventory observed(const workspace::BuildSession& session) {
    // Record the compiler's own probes, before pruning. Even an import used
    // only by an unreachable declaration can change source admission.
    if (session.sources.has_redirects())
        return {};
    const auto standard = workspace::source_path(tools() / "standard" / "packages");
    Inventory inventory;
    for (const auto& spelling : session.sources.dependencies()) {
        const auto file = path_from_utf8(spelling).make_preferred();
        if (file.filename() == "workspace.hap" || file.extension() != ".hap")
            continue;
        const auto dir = file.parent_path();
        const auto relative = dir.lexically_relative(standard);
        std::string name;
        if (!relative.empty() && *relative.begin() != "..")
            name = "$" + utf8(relative);
        else if (const auto* local = session.graph.local.at(dir))
            name = local->name;
        else if (const auto* external = session.graph.external.at(dir))
            name = external->name;
        else
            return {};
        auto& modules = inventory[name];
        if (file.filename() != "package.hap")
            modules.insert(utf8(file.stem()));
    }
    return inventory;
}

std::optional<Digest> Cache::sources(workspace::BuildSession& session, const Inventory& inventory) {
    if (inventory.empty())
        return {};
    Writer bytes;
    // Restrict receipt entries to known logical owners and module names.
    // Never use an arbitrary filename supplied by a previous build.
    const auto standard = tools() / "standard";
    workspace::Library library(standard, &session.sources);
    auto include = [&](const fs::path& path, const std::string* locked = nullptr) {
        const auto file = utf8(path);
        const std::lock_guard lock(access);
        auto i = source_files.find(file);
        if (i == source_files.end()) {
            if (!session.sources.exists(path) || session.sources.has_redirects())
                return false;
            if (locked)
                dist::verify_file(path, *locked, &session.sources);
            const auto& text = session.sources.source(path).text;
            i = source_files.emplace(file, sha256(view(text))).first;
        }
        bytes.text(file);
        bytes.raw(i->second);
        return true;
    };
    bool used_standard = false;
    std::set<std::string> used_releases;
    for (const auto& [owner, modules] : inventory) {
        bytes.text(owner);
        fs::path directory;
        const dist::Member* external = nullptr;
        if (owner.starts_with('$')) {
            const auto name = owner.substr(1);
            if (!library.owners().contains(name))
                return {};
            directory = standard / "packages" / path_from_utf8(name);
            used_standard = true;
        } else if (const auto i = session.graph.local.packages.find(owner);
                   i != session.graph.local.packages.end())
            directory = i->second.directory;
        else if (const auto member = session.graph.external.packages.find(owner);
                 member != session.graph.external.packages.end()) {
            external = &member->second;
            directory = external->info.directory;
            used_releases.insert(external->info.library);
        } else
            return {};
        directory.make_preferred();
        if (!include(directory / "package.hap"))
            return {};
        for (const auto& stem : modules) {
            try {
                dist::module_name(stem);
            } catch (const std::exception&) {
                return {};
            }
            if (external && !external->sources.contains(stem))
                return {};
            if (!include(directory / path_from_utf8(stem + ".hap"),
                         external ? &external->sources.at(stem) : nullptr))
                return {};
        }
    }
    if (used_standard && !include(standard / "packages" / "workspace.hap"))
        return {};
    for (const auto& name : used_releases) {
        const auto& pin = session.graph.external.pins.at(name);
        bytes.text(name);
        bytes.text(pin.release);
        bytes.text(pin.sha256);
    }
    return sha256(bytes.data());
}

std::string change(const Fingerprint& before, const Fingerprint& after) {
    if (before.compiler != after.compiler)
        return "compiler changed";
    if (before.settings != after.settings)
        return "build settings changed";
    if (before.resources != after.resources)
        return "resources changed";
    if (before.sources != after.sources)
        return "sources changed";
    if (before.runtime != after.runtime)
        return "runtime changed";
    return {};
}
} // namespace hap::driver::workspaces

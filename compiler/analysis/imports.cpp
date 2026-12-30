#include "analysis/index.hpp"
#include "workspace/catalog.hpp"
#include "common/standard.hpp"

namespace hap::analysis {
namespace fs = std::filesystem;

// Complete one level at a time, including unfinished paths. Looking at a
// namespace does not load every module below it or create an import.
void Index::standard_names(workspace::Query& snapshot, const fs::path& standard) {
    std::set<std::string_view> visited;
    std::set<std::string> families;
    const auto& catalog = hap::standard::catalog();
    const auto list = [&](const std::string& path) {
        if (!families.insert(path).second)
            return;
        for (auto child : hap::standard::children(path))
            doc.aliases.try_emplace(std::string(child), "");
    };
    for (const auto& line : doc.lines) {
        const auto& row = line.tokens;
        for (size_t i = 0; i + 1 < row.size(); ++i) {
            if (!row[i].is("std") || !row[i + 1].is(".") || (i && row[i - 1].is(".")))
                continue;
            const bool more = i + 3 < row.size() && row[i + 3].is(".");
            if (!more)
                list("std");
            if (i + 2 >= row.size() || row[i + 2].kind != TokenKind::name)
                continue;
            const auto family = "std." + row[i + 2].text;
            const auto* entry = hap::standard::module(family);
            if (more) {
                list(family);
                if (i + 4 < row.size() && row[i + 4].kind == TokenKind::name)
                    if (const auto* child = hap::standard::module(family + "." + row[i + 4].text))
                        entry = child;
            }
            if (!entry || !visited.insert(entry->name).second)
                continue;
            const auto qualified = std::string(entry->name);
            const auto module = "$std/" + std::string(entry->stem);
            try {
                const auto path = workspace::standard_module(standard, entry->name);
                const auto& source = snapshot.source(path);
                if (source.file != doc.file)
                    declarations(source, snapshot.parsed(path), module, false);
                doc.aliases[qualified] = module;
            } catch (const std::exception&) {
                // A failed import already has a diagnostic from resolution.
                // Keep catalog completion available while that file is edited.
            }
            const auto prefix = qualified + ".";
            for (auto it = catalog.lower_bound(prefix); it != catalog.end() && it->first.starts_with(prefix);
                 ++it) {
                if (it->second.stem == entry->stem)
                    doc.aliases[std::string(it->first)] =
                        module + std::string(it->first.substr(qualified.size()));
            }
        }
    }
}

std::vector<workspace::ModuleProbe> Index::module_probes() const {
    // Look only at identifier paths. The workspace decides which of
    // these are imports and applies package visibility and library lock checks.
    std::set<std::pair<std::string, std::string>> seen;
    std::vector<workspace::ModuleProbe> probes;
    for (const auto& line : doc.lines) {
        const auto& row = line.tokens;
        for (size_t i = 0; i + 3 < row.size(); ++i) {
            if (row[i].kind != TokenKind::name || row[i].is("std") || (i && row[i - 1].is(".")) ||
                !row[i + 1].is(".") || row[i + 2].kind != TokenKind::name || !row[i + 3].is("."))
                continue;
            if (seen.emplace(row[i].text, row[i + 2].text).second)
                probes.push_back({row[i].text, row[i + 2].text, row[i + 2].at});
        }
    }
    return probes;
}

void Index::imports(const std::vector<SourceUnit>& units, std::span<const workspace::ModuleProbe> probes,
                    const fs::path& standard, workspace::Query& snapshot) {
    standard_names(snapshot, standard);
    struct Interface {
        fs::path file;
        std::set<std::string> prefixes;
    };
    std::map<std::string, Interface> visible;
    for (const auto& probe : probes) {
        if (probe.file.empty())
            continue;
        auto& item = visible[probe.module];
        item.file = probe.file;
        item.prefixes.insert(probe.alias + "." + probe.name);
    }
    if (!units.empty()) {
        for (const auto& [name, key] : units.back().aliases) {
            if (!key.starts_with("$std/"))
                visible[key.substr(0, key.rfind('.'))].prefixes.insert(name.substr(0, name.rfind('.')));
        }
        for (const auto& unit : units)
            if (auto found = visible.find(unit.module); found != visible.end())
                found->second.file = path_from_utf8(unit.file);
    }
    for (const auto& [module, item] : visible) {
        if (item.file.empty())
            continue;
        // Keep the entire public interface even when executable compilation
        // would discard most members. A probe cannot introduce an IR unit.
        try {
            const auto& source = snapshot.source(item.file);
            if (source.file == doc.file)
                continue;
            declarations(source, snapshot.parsed(item.file), module, false);
        } catch (const std::runtime_error&) {
            // A probe is advisory. If a dependency cannot be read or
            // parsed, keep the root's declarations and diagnostics.
            continue;
        }
        const auto prefix = module + ".";
        for (const auto& alias : item.prefixes) {
            doc.aliases.emplace(alias, module);
            for (auto i = exports.lower_bound(prefix); i != exports.end() && i->first.starts_with(prefix);
                 ++i)
                doc.aliases.emplace(alias + i->first.substr(module.size()), i->first);
        }
    }
}
} // namespace hap::analysis

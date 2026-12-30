#include "workspace/snapshot.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
#include <utility>

namespace hap::workspace {
namespace fs = std::filesystem;
bool PathOrder::operator()(const fs::path& a, const fs::path& b) const {
#ifdef _WIN32
    return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_LESS_THAN;
#else
    return a < b;
#endif
}
fs::path source_path(const fs::path& path) {
    auto absolute = fs::absolute(path).lexically_normal();
    std::error_code error;
    auto canonical = fs::weakly_canonical(absolute, error);
    return (error ? absolute : canonical).make_preferred();
}

Snapshot::Snapshot(Overlays open) {
    for (auto& [file, text] : open) {
        const auto path = source_path(file);
        File entry{true, Source{utf8(path), std::move(text)}, {}};
        if (!files.emplace(path, std::move(entry)).second)
            throw std::invalid_argument("duplicate source overlay");
    }
}
Snapshot::Files::iterator Query::lookup(const fs::path& file) {
    // The usual case is a repeated probe of a canonical package path. Avoid
    // another filesystem traversal for an input already in this snapshot.
    if (const auto i = snapshot.files.find(file); i != snapshot.files.end()) {
        paths.insert(utf8(i->first));
        return i;
    }
    const auto path = source_path(file);
    if (file.is_absolute() && fs::path(file).make_preferred() != path)
        redirected = true;
    auto [it, fresh] = snapshot.files.try_emplace(path);
    auto& entry = it->second;
    if (fresh) {
        std::error_code error;
        entry.present = fs::is_regular_file(path, error);
    }
    paths.insert(utf8(it->first));
    return it;
}
bool Query::exists(const fs::path& file) {
    const std::lock_guard lock(snapshot.access);
    return lookup(file)->second.present;
}
const Source& Query::source(const fs::path& file) {
    const std::lock_guard lock(snapshot.access);
    auto& [path, entry] = *lookup(file);
    if (!entry.present)
        throw std::runtime_error("cannot open " + utf8(file));
    if (!entry.source)
        entry.source = Source::read(path);
    return *entry.source;
}
const Block& Query::parsed(const fs::path& file) {
    const std::lock_guard lock(snapshot.access);
    auto& input = lookup(file)->second;
    if (!input.syntax)
        input.syntax = parse(source(file));
    return *input.syntax;
}
Block parse_file(const fs::path& file, Query* snapshot) {
    return snapshot ? snapshot->parsed(file) : parse(Source::read(file));
}
} // namespace hap::workspace

#pragma once

#include "artifact/bytes.hpp"
#include "workspace/pins.hpp"

namespace hap::workspace::dist {
inline constexpr size_t max_archive = 64 * 1024 * 1024;
inline constexpr size_t max_source = 8 * 1024 * 1024;
struct Member {
    manifest::Package info;
    std::map<std::string, std::string, std::less<>> sources;
};
struct Archive {
    std::string name, version;
    Pins dependencies;
    std::map<std::string, Member, std::less<>> members;
};

// Archives carry module names and bytes. They never carry filesystem paths,
// tool arguments, development profiles, application resources or build hooks.
void module_name(std::string_view stem);
std::string package_text(const manifest::Package&);
artifact::Bytes encode(const Archive&);
Archive decode(artifact::View bytes, const std::filesystem::path& directory);
} // namespace hap::workspace::dist

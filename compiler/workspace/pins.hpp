#pragma once

#include "workspace/manifest.hpp"

namespace hap::workspace::dist {
// The URL is the version selection. The digest is optional only on a
// direct workspace declaration. A lock or a published edge always pins it.
struct Pin {
    std::string name, release, sha256;
    bool operator==(const Pin&) const = default;
};
using Pins = std::map<std::string, Pin, std::less<>>;
inline constexpr size_t max_libraries = 256;

struct Asset {
    std::string repository, tag, file, version;
};
Asset asset(std::string_view url);
bool digest(std::string_view sha256);
void library_name(std::string_view name);
void validate(const Pin&, bool locked = true);
Pins declarations(const E& workspace);
Pins locked(const E& lock);
std::string lock_text(const Pins&);
} // namespace hap::workspace::dist

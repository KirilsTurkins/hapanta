#pragma once

#include "syntax/source.hpp"

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace hap::workspace {
class Query;
struct Project {
    std::wstring entry, tests;
    std::vector<std::wstring> grants, rights;
    std::wstring files;
    std::map<std::string, std::filesystem::path> resources;
    bool transactional_queue = false;
    bool has(std::wstring_view role) const;
};
Project project(const std::filesystem::path& directory, bool development = true, Query* sources = nullptr);
// Inspect the launch profile without opening application resources. A
// prerequisite may still have to generate those files.
Project launch_profile(const std::filesystem::path& directory, Query* sources);
std::map<std::string, Span> entry_grants(const std::filesystem::path& source, Query& sources);
} // namespace hap::workspace

#pragma once

#include "release/file.hpp"

#include <filesystem>

namespace hap::workspace {
class Query;
}
namespace hap::driver {
// Shared by explicit pack and workspace pack tasks. Only the names of the
// requested roles, never local grant settings, enter a release.
std::filesystem::path project_release(const std::filesystem::path& root, bool project_roles,
                                      release::Manifest&, std::vector<std::filesystem::path>& inputs,
                                      size_t& remaining, workspace::Query* sources = nullptr);
} // namespace hap::driver

#pragma once

#include <optional>

namespace hap::driver {
// A path to workspace.hap always addresses the whole workspace. A
// directory containing package.hap continues to address that package.
std::optional<int> workspace_command(int argc, wchar_t** argv);
} // namespace hap::driver

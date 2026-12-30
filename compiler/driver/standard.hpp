#pragma once

#include <filesystem>
#include <string>

namespace hap::driver {
int standard_command(int argc, wchar_t** argv);
int standard_helpers(const std::filesystem::path& root, const std::string& requested);
int standard_modules(const std::string& requested);
int standard_packages(const std::filesystem::path& root, const std::string& requested);
} // namespace hap::driver

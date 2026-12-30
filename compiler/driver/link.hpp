#pragma once

#include "pipeline/local.hpp"
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

namespace hap::release {
struct Application;
}
namespace hap::driver {
#ifdef _WIN32
inline constexpr wchar_t executable_suffix[] = L".exe";
inline constexpr char target_name[] = "Windows x64 COFF";
#else
inline constexpr wchar_t executable_suffix[] = L"";
#if defined(__APPLE__) && defined(__aarch64__)
inline constexpr char target_name[] = "macOS arm64 Mach-O";
inline constexpr char platform_id[] = "macos-arm64 Mach-O";
#elif defined(__APPLE__)
inline constexpr char target_name[] = "macOS x86-64 Mach-O";
inline constexpr char platform_id[] = "macos-x64 Mach-O";
#else
inline constexpr char target_name[] = "Linux x86-64 ELF64";
inline constexpr char platform_id[] = "linux-x64 ELF64";
#endif
#endif
bool same_file(const std::filesystem::path&, const std::filesystem::path&);
void preflight(const std::filesystem::path& output, const wchar_t* extension, bool force,
               std::span<const std::filesystem::path> inputs = {});
struct Products {
    std::filesystem::path object, executable, debug_map;
    bool force = false;
    bool run = false;
    bool integration = false;
    bool timings = false;
    bool link = true;
    bool window = false;
    std::vector<std::wstring> arguments;
    // Workspace workers isolate child output and run tools from the root.
    std::wstring working_directory;
    std::string* transcript = nullptr;
    std::string* support = nullptr;
};
int materialize(const Products&, const std::filesystem::path& source, pipeline::NativeProgram&&,
                std::optional<release::Application>&&, const machine::LocalMachine&);
} // namespace hap::driver

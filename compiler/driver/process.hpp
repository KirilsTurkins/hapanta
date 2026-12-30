#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace hap::driver {
std::filesystem::path tools();
int execute(const std::filesystem::path& executable, const std::vector<std::wstring>& arguments,
            const wchar_t* cwd = nullptr, std::string* transcript = nullptr);
// Drain the entire pipe even when the report has reached its limit. A noisy
// test must not stall other workers or consume an unbounded amount of memory.
inline void capture(std::string& transcript, const char* bytes, size_t count) {
    constexpr size_t limit = 1024 * 1024;
    if (transcript.size() <= limit) {
        const auto room = limit - transcript.size();
        transcript.append(bytes, count < room ? count : room);
        if (count > room)
            transcript += "\n[output truncated after 1 MiB]\n";
    }
}
std::filesystem::path compiler_image();
#ifndef _WIN32
int link_native(const std::filesystem::path& object, const std::filesystem::path& output,
                std::string* transcript);
#endif
int run_tool(std::wstring_view name, const std::vector<std::wstring>& arguments = {});
} // namespace hap::driver

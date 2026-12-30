#pragma once
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace hap::development {
inline std::filesystem::path file_path(std::string_view value) {
    return std::filesystem::path(std::u8string(value.begin(), value.end()));
}
struct Connection {
    std::string authority, instance, certificate;
};
using Handle = std::shared_ptr<void>;
std::wstring current_sid();
Handle publish(const std::filesystem::path& file, const Connection& info);
Connection read(const std::filesystem::path& file);
Handle challenge(const std::string& instance, const std::string& code);
void approve(const std::string& instance, const std::string& code);
bool approved(const Handle& handle);
} // namespace hap::development

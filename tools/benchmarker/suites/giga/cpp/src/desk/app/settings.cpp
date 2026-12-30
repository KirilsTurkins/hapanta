#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "settings.hpp"
#include <charconv>
#include <stdexcept>
#include <string_view>

namespace desk {
namespace {
std::string_view properties() {
    auto info = FindResource(nullptr, TEXT("APPLICATION"), RT_RCDATA);
    auto data = info ? LoadResource(nullptr, info) : nullptr;
    auto bytes = data ? static_cast<const char*>(LockResource(data)) : nullptr;
    if (!bytes)
        throw std::runtime_error("missing application.properties");
    return {bytes, SizeofResource(nullptr, info)};
}
} // namespace

std::size_t watchLimit() {
    auto line = properties();
    if (line.ends_with('\n')) {
        line.remove_suffix(1);
        if (line.ends_with('\r'))
            line.remove_suffix(1);
    }
    constexpr std::string_view key = "watches.limit=";
    if (line.starts_with(key)) {
        line.remove_prefix(key.size());
        std::size_t limit{};
        const auto end = line.data() + line.size();
        auto [next, error] = std::from_chars(line.data(), end, limit);
        if (error == std::errc{} && next == end && !line.starts_with('0') && limit >= 1 && limit <= 32)
            return limit;
    }
    throw std::runtime_error("invalid watches.limit in application.properties");
}
} // namespace desk

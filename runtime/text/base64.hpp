#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace hap::rt::encoding {
// Native wire buffers. The language-level array operations live in std.bytes.
std::string base64(std::string_view bytes);
std::optional<std::string> unbase64(std::string_view text);
} // namespace hap::rt::encoding

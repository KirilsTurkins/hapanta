#pragma once

#include <string>
#include <string_view>

namespace desk::base64 {
std::string encode(std::string_view raw);
std::string decode(std::string_view segment);
} // namespace desk::base64

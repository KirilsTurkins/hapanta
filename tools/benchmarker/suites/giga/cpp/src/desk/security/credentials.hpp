#pragma once

#include <string>
#include <string_view>

namespace desk {
std::string mac(std::string_view key, std::string_view data);
bool fixedEqual(std::string_view a, std::string_view b);
bool matches(std::string_view secret, std::string_view key, std::string_view proof);
} // namespace desk

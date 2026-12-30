#pragma once
#include "core/value.hpp"
#include <optional>

namespace hap::rt::lib {
struct Uri {
    std::string scheme, authority, path, query, fragment;
    bool has_authority = false, has_query = false, has_fragment = false;
};
std::optional<size_t> parse_uri(std::string_view input, Uri& result);
V unescape(std::string_view input);
std::string escape(std::string_view input);
} // namespace hap::rt::lib

#pragma once
#include "core/value.hpp"

namespace hap::rt::lib {
// Canonical, versioned storage for passive Hapanta data and closed forms.
std::string pack(const V& x);
V unpack(std::string_view s);
std::string ordered_key(const V& x);
std::string digest(std::string_view s);
} // namespace hap::rt::lib

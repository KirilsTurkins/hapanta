#pragma once

#include "release/file.hpp"

#include <iosfwd>

namespace hap::release {
void describe(std::ostream&, const Application&, bool json, size_t component_notice_bytes = 0);
} // namespace hap::release

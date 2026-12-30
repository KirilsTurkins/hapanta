#pragma once

#include "core/value.hpp"

namespace hap::rt {
V decode_radix(const V& bases, const V& digits);
V decode_text(const V& target, const V& data);
} // namespace hap::rt

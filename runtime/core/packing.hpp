#pragma once
#include "core/value.hpp"

namespace hap::rt {
V pack_numbers(const V& target, const V& source);
HAP_ENTRY P hp_utf8(P, P source, Site tags, Site site);
} // namespace hap::rt

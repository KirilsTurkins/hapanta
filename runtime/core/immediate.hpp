#pragma once
#include "core/value.hpp"

namespace hap::rt {
void print_text(std::string_view value, Site performed);
std::string read_text(Site performed);
HAP_ENTRY P hp_io_now(Site name, P arg, Site call, Site performed);
HAP_ENTRY P hp_call_now(P fn, P a, P b, Site call, Site performed);
HAP_ENTRY P hp_read_tag(P data, P, Site name, Site site);
P map_reply(P wrapper, const V& reply, Site site);
} // namespace hap::rt

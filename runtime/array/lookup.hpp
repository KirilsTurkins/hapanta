#pragma once

#include "core/value.hpp"
#include <optional>

namespace hap::rt {
struct PreparedIndex;
P indexed_boxes(P fn);
std::optional<size_t> indexed_position(P fn, P query, bool boxed);
std::optional<V> indexed_projection(P source, std::string_view fields, size_t pos);
HAP_ENTRY P hp_index_value(P fn, P query, P source, Site plan);
V indexed_lookup(PreparedIndex& index, const V& queries);
V lookup_keys(const V& keys, const V& queries);
inline V location(size_t i) {
    return i == unknown ? tag("absent", unit()) : tag("found", natural(i));
}
} // namespace hap::rt

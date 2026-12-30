#pragma once

#include "core/value.hpp"

namespace hap::rt {
// Rows can have separately shaped fields. Widen only extents, leaving
// field names, axis names, ranks, scalar types and nominal keys intact.
// A failed match never modifies the previous prototype or a shared row.
bool join_record_shape(V& previous, const V& incoming);
V mix_records(const V& data);
} // namespace hap::rt

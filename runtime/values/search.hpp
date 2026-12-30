#pragma once

#include "values/space.hpp"

namespace hap::rt::transient {
// All successful offsets are nonnegative. A miss is the tagged
// integer -1. Zero is reserved for an unsupported operation.
inline constexpr Word no_offset = number_word(-1);

inline Word required_offset(Word position) {
    return position == no_offset ? 0 : position;
}
inline Word search_result(Space& space, Word position) {
    if (!position)
        return 0;
    return position == no_offset ? tag_value(space, "absent", nothing) : tag_value(space, "found", position);
}
} // namespace hap::rt::transient

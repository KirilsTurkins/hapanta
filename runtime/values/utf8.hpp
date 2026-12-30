#pragma once
#include <hapanta/detail/calling.h>
#include "text/utf8.hpp"

namespace hap::rt::transient {
using Utf8Prefix = size_t (HAPANTA_CALL *)(const char*, size_t);

// Generated code certifies whole scalars only. A suspicious block and
// the last bytes are decoded here, preserving the original error offset.
inline size_t invalid_offset(std::string_view input, Utf8Prefix prefix) {
    if (!prefix || input.size() < 33)
        return invalid_utf8(input);
    const auto at = prefix(input.data(), input.size());
    const auto bad = invalid_utf8(input.substr(at));
    return bad == input.npos ? bad : at + bad;
}
} // namespace hap::rt::transient

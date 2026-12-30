#pragma once

#include "common/reduction_input.hpp"
#include "core/algorithm.hpp"
#include "core/slice.hpp"

namespace hap::rt {
// Keep the selected slice of an immutable column in its original
// representation. On an unsupported layout or insufficient proof,
// retry the existing full-width method before ordered evaluation.
inline bool reduce_i32(Checked code, const V& data, int32_t* dst, size_t count) {
    const auto* part = borrowed(data);
    const auto& base = part ? *part->owner : *data.payload;
    const auto upper = base.i32_upper();
    if (upper <= UINT16_MAX) {
        const auto width = upper <= UINT8_MAX ? 1u : 2u;
        if (const auto* raw = base.compact_data(width)) {
            const ReductionInput source{upper, width};
            const auto first = part ? part->first : 0;
            const auto* input = static_cast<const uint8_t*>(raw) + first * width;
            if (code(&source, input, dst, count) == 0)
                return true;
        }
    }
    const ReductionInput full{upper, 4};
    return code(&full, elements<int32_t>(data).data(), dst, count) == 0;
}
} // namespace hap::rt

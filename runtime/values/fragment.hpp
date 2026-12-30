#pragma once

#include <cstddef>
#include <cstdint>

namespace hap::rt::transient {
// A checked slice never pads a take or silently clips a drop. Leave
// those cases to the ordinary operation with its original diagnostics.
struct Fragment {
    size_t start, length;

    bool shorten(int64_t count, bool take) {
        // An immediate signed integer has at most 61 bits.
        auto size = static_cast<size_t>(count < 0 ? -count : count);
        if (size > length)
            return false;
        if (count < 0 && take)
            start += length - size;
        if (count >= 0 && !take)
            start += size;
        length = take ? size : length - size;
        return true;
    }
};
} // namespace hap::rt::transient

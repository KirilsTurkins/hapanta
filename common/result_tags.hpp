#pragma once
#include <string_view>

namespace hap {
inline constexpr char packing_tags[] = "packed\0mismatch";

// Two names at the start of a length-delimited instruction descriptor.
// Composite instructions can append original source locations.
struct ResultTags {
    std::string_view success, failure;
    explicit ResultTags(std::string_view bytes) {
        const auto split = bytes.find('\0');
        if (split == bytes.npos)
            return;
        success = bytes.substr(0, split);
        bytes.remove_prefix(split + 1);
        failure = bytes.substr(0, bytes.find('\0'));
    }
    bool valid() const {
        return !success.empty() && !failure.empty() && success != failure;
    }
};
} // namespace hap

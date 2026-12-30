#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace hap::ir {
// A population count is invariant under a common rotation. Offsets
// therefore start at zero even when the equation rotates backwards.
struct CyclicCount {
    static constexpr auto entry = "hp_try_cyclic_count";
    std::vector<unsigned> offsets;
    bool words = false;
    bool complement = false;
    uint32_t equal = 0;
    bool valid() const {
        return (offsets.empty() || (offsets.front() == 0 && offsets.back() <= 4096 && offsets.size() <= 32 &&
                                    std::adjacent_find(offsets.begin(), offsets.end(),
                                                       std::greater_equal<>()) == offsets.end())) &&
               (words || !equal);
    }
    bool dyad() const {
        return false;
    }
    uint64_t layout() const {
        return (offsets.empty() ? 0 : offsets.back()) | (uint64_t(words) << 16) |
               (uint64_t(complement) << 17);
    }
    std::string metadata() const {
        return {};
    }
};
} // namespace hap::ir

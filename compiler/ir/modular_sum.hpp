#pragma once
#include <cstdint>
#include <string>

namespace hap::ir {
// A complete modular orbit, counted with multiplicity. The checked
// input and its length reach the native entry separately.
struct ModularSum {
    static constexpr auto entry = "hp_try_modular_sum";
    int32_t stride, offset;
    bool valid() const {
        return true;
    }
    bool dyad() const {
        return true;
    }
    std::string metadata() const {
        return {};
    }
    uint64_t layout() const {
        return uint32_t(stride) | (uint64_t(uint32_t(offset)) << 32);
    }
};
} // namespace hap::ir

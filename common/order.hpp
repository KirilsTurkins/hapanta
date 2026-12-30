#pragma once
#include <cstdint>

namespace hap {
enum class OrderQuery : uint8_t { discordance, rising, distinct, first, boundaries };
struct OrderFrame {
    const int32_t* probes = nullptr;
    uint64_t count = 0;
    int32_t bias = 0;
    uint32_t range = 0;
};
} // namespace hap

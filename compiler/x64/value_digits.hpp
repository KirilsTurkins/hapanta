#pragma once

#include <algorithm>
#include <cstdint>

namespace hap::x64::value_code {
// Maximum input length for which every accepted digit sequence fits
// a positive compact integer, within the word helper's 32-byte limit.
// A high offset can make the largest radix digit unreachable.
constexpr unsigned digit_limit(unsigned base, unsigned offset) {
    if (base < 2 || base > 256 || offset > 255)
        return 0;
    constexpr uint64_t limit = (uint64_t{1} << 60) - 1;
    const auto largest = std::min(base - 1, 255 - offset);
    const auto bound = (limit - largest) / base;
    uint64_t worst = 0;
    unsigned n = 0;
    while (n < 32 && worst <= bound) {
        worst = worst * base + largest;
        ++n;
    }
    return n;
}
} // namespace hap::x64::value_code

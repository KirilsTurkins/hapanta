#pragma once
#include <cstdint>

namespace hap::rt::lib {
// The edition converts a wall-clock word from 100 ns units since
// 1601 to the public Unix nanosecond representation. Keep the same
// boundary for clock reads and file timestamps on both hosts.
inline bool host_ticks(int64_t seconds, long nanos, uint64_t& ticks) {
    const auto value = (static_cast<__int128>(seconds) + 11644473600LL) * 10000000 + nanos / 100;
    if (value < 0 || value > UINT64_MAX)
        return false;
    ticks = static_cast<uint64_t>(value);
    return true;
}
} // namespace hap::rt::lib

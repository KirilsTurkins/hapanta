#pragma once
#include "standard/desktop/windows.hpp"
#include <psapi.h>

namespace hap::rt::lib {
inline V process_usage(HANDLE process, bool child = false) {
    auto time_value = [](FILETIME t) { return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
    FILETIME created{}, end{}, kernel{}, user{};
    PROCESS_MEMORY_COUNTERS_EX memory{};
    if (!GetProcessTimes(process, &created, &end, &kernel, &user) ||
        !GetProcessMemoryInfo(process, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory)))
        return outcome("unavailable");
    Fields values{{"pid", natural(GetProcessId(process))}, {"started", natural(time_value(created))},
        {"kernel", natural(time_value(kernel))}, {"user", natural(time_value(user))},
        {"resident", natural(memory.WorkingSetSize)}, {"peakResident", natural(memory.PeakWorkingSetSize)},
        {"privateBytes", natural(memory.PrivateUsage)}};
    if (child) {
        ULONG64 cycles{};
        DWORD_PTR mask{}, system{};
        if (!QueryProcessCycleTime(process, &cycles) || !GetProcessAffinityMask(process, &mask, &system))
            return outcome("unavailable");
        values.emplace("cycles", natural(cycles));
        values.emplace("processorMask", natural(mask));
    }
    return tag("usage", record(std::move(values)));
}
} // namespace hap::rt::lib

#include "standard/data/providers.hpp"
#include "standard/system/machine.hpp"
#include <time.h>
#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/ps/IOPSKeys.h>
#include <IOKit/ps/IOPowerSources.h>
#else
#include <filesystem>
#include <fstream>
#endif

namespace hap::rt::lib {
namespace {
// Keep unknown measurements distinct from zero. Several batteries can be
// visible on the same machine and a supply can disappear while reading it.
struct Supply {
    unsigned line = 255, batteries = 0, samples = 0, charge = 0;
    uint32_t seconds = UINT32_MAX;
    bool charging = false;
    void observe(int percent, int64_t duration, bool active) {
        ++batteries;
        charging |= active;
        if (percent >= 0 && percent <= 100) {
            charge += percent;
            ++samples;
        }
        seconds = batteries == 1 && duration >= 0 && duration < UINT32_MAX && !active
                      ? static_cast<uint32_t>(duration)
                      : UINT32_MAX;
    }
    unsigned percent() const {
        return samples && samples == batteries ? charge / samples : 255;
    }
    unsigned flags() const {
        if (!batteries)
            return 128;
        unsigned level = percent();
        if (level == 255)
            return charging ? 8 : 255;
        return (charging ? 8u : 0u) | (level < 5 ? 4u : level < 33 ? 2u : level > 66 ? 1u : 0u);
    }
};
#ifdef __APPLE__
int number(CFDictionaryRef dict, CFStringRef name) {
    auto value = CFDictionaryGetValue(dict, name);
    int result;
    return value && CFGetTypeID(value) == CFNumberGetTypeID() &&
                   CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberIntType, &result)
               ? result
               : -1;
}
bool query(Supply& supply) {
    auto info = IOPSCopyPowerSourcesInfo();
    if (!info)
        return false;
    auto sources = IOPSCopyPowerSourcesList(info);
    if (!sources) {
        CFRelease(info);
        return false;
    }
    auto count = CFArrayGetCount(sources);
    for (CFIndex index = 0; index < count; ++index) {
        auto row = IOPSGetPowerSourceDescription(info, CFArrayGetValueAtIndex(sources, index));
        if (!row || CFDictionaryGetValue(row, CFSTR(kIOPSIsPresentKey)) == kCFBooleanFalse)
            continue;
        auto state = CFDictionaryGetValue(row, CFSTR(kIOPSPowerSourceStateKey));
        if (state && CFEqual(state, CFSTR(kIOPSACPowerValue)))
            supply.line = 1;
        if (state && CFEqual(state, CFSTR(kIOPSBatteryPowerValue)))
            supply.line = 0;
        int now = number(row, CFSTR(kIOPSCurrentCapacityKey)), max = number(row, CFSTR(kIOPSMaxCapacityKey));
        int time = number(row, CFSTR(kIOPSTimeToEmptyKey));
        supply.observe(max > 0 && now >= 0 && now <= max ? static_cast<int>(int64_t(now) * 100 / max) : -1,
                       int64_t(time) * 60,
                       CFDictionaryGetValue(row, CFSTR(kIOPSIsChargingKey)) == kCFBooleanTrue);
    }
    CFRelease(sources);
    CFRelease(info);
    return true;
}
#else
int read_number(const std::filesystem::path& path) {
    std::ifstream in(path);
    int n;
    return in >> n ? n : -1;
}
bool query(Supply& supply) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::directory_iterator item("/sys/class/power_supply", ec), end;
    if (ec == std::errc::no_such_file_or_directory)
        return true;
    bool discharging = false;
    for (; !ec && item != end; item.increment(ec)) {
        const auto& base = item->path();
        std::string kind, status, scope;
        std::ifstream(base / "type") >> kind;
        std::ifstream(base / "scope") >> scope;
        if (scope == "Device")
            continue;
        if (kind != "Battery") {
            int online = read_number(base / "online");
            if (online == 1 || (online == 0 && supply.line != 1))
                supply.line = online;
            continue;
        }
        if (read_number(base / "present") == 0)
            continue;
        std::ifstream(base / "status") >> status;
        discharging |= status == "Discharging";
        supply.observe(read_number(base / "capacity"), read_number(base / "time_to_empty_now"),
                       status == "Charging");
    }
    if (supply.line == 255 && (discharging || supply.charging))
        supply.line = supply.charging;
    return !ec;
}
#endif
uint64_t ticks(const timespec& t) {
    return uint64_t(t.tv_sec) * 10000000 + t.tv_nsec / 100;
}
} // namespace
HAP_STD(machine,Power){
    handle<Machine>(a);
    Supply p;
    timespec elapsed{}, awake{};
#ifdef __APPLE__
    constexpr auto continuous = CLOCK_MONOTONIC_RAW, active = CLOCK_UPTIME_RAW;
#else
    constexpr auto continuous = CLOCK_BOOTTIME, active = CLOCK_MONOTONIC;
#endif
    if (!query(p) || clock_gettime(active, &awake) || clock_gettime(continuous, &elapsed))
        return outcome("unavailable");
    return tag("power", record({{"elapsed", natural(ticks(elapsed))},
                                {"awake", natural(std::min(ticks(elapsed), ticks(awake)))},
                                {"line", natural(p.line)},
                                {"flags", natural(p.flags())},
                                {"percent", natural(p.percent())},
                                {"seconds", natural(p.seconds)}}));
}
} // namespace hap::rt::lib

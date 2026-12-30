#pragma once

#include "common/device/targets.hpp"
#ifdef _WIN32
#include "common/device/intel.hpp"
#include "common/device/nvidia.hpp"
#include <string_view>

namespace hap::device {
// This is only a visibility filter. A preference never enables an
// unqualified architecture or allows a foreign image to run.
enum class Preference { automatic, nvidia, intel, off };
inline Preference preference() noexcept {
    wchar_t buffer[16]{};
    const auto n = GetEnvironmentVariableW(L"HAPANTA_GPU", buffer, 16);
    if (!n)
        return Preference::automatic;
    if (n >= 16)
        return Preference::off;
    const std::wstring_view value{buffer, n};
    if (value == L"auto")
        return Preference::automatic;
    if (value == L"nvidia")
        return Preference::nvidia;
    if (value == L"intel")
        return Preference::intel;
    return Preference::off;
}
inline bool allowed(Preference choice, Target target) noexcept {
    return choice == Preference::automatic || (choice == Preference::nvidia && target == Target::sm75) ||
           (choice == Preference::intel && target == Target::xe_lp);
}
struct Visible {
    Preference policy = preference();
    bool nvidia() const noexcept {
        return allowed(policy, Target::sm75) && device::nvidia::driver().select() >= 0;
    }
    bool intel() const noexcept {
        return allowed(policy, Target::xe_lp) && device::intel::driver().select().device;
    }
};
} // namespace hap::device
#else
namespace hap::device {
enum class Preference { off };
inline Preference preference() noexcept { return Preference::off; }
inline bool allowed(Preference, Target) noexcept { return false; }
// Linux currently compiles marked regions to their verified CPU twins.
struct Visible {
    bool nvidia() const noexcept { return false; }
    bool intel() const noexcept { return false; }
};
} // namespace hap::device
#endif

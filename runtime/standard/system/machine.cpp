#include "standard/system/process_usage.hpp"
#include "standard/data/providers.hpp"
#include "standard/security/grant.hpp"
#include "standard/system/machine.hpp"
#include "standard/desktop/windows.hpp"
#include <array>
#include <bit>
#include <cfgmgr32.h>
#include <psapi.h>
#include <realtimeapiset.h>
#include <sddl.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <userenv.h>
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "cfgmgr32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "userenv.lib")

namespace hap::rt::lib {
namespace {
struct Identity final : Opaque {};
} // namespace
HAP_GRANT(system) {
    bare(value);
    return resource(std::make_shared<Machine>());
}
HAP_GRANT(user) {
    bare(value);
    return resource(std::make_shared<Identity>());
}
HAP_STD(machine,Info) {
    handle<Machine>(a);
    SYSTEM_INFO host{}, process{};
    GetNativeSystemInfo(&host);
    GetSystemInfo(&process);
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (!GlobalMemoryStatusEx(&memory))
        return outcome("unavailable");
    return tag("info", record({{"platform", text("windows")},
                               {"architecture", natural(host.wProcessorArchitecture)},
                               {"processArchitecture", natural(process.wProcessorArchitecture)},
                               {"cpuCount", natural(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS))},
                               {"pageSize", natural(host.dwPageSize)},
                               {"memory", natural(memory.ullTotalPhys)},
                               {"available", natural(memory.ullAvailPhys)}}));
}

namespace {
uint64_t ticks(FILETIME t) {
    return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime;
}
} // namespace
HAP_STD(machine,Clock) {
    handle<Machine>(a);
    FILETIME now{};
    GetSystemTimePreciseAsFileTime(&now);
    return tag("clock", record({{"ticks", natural(ticks(now))}, {"uptimeMs", natural(GetTickCount64())}}));
}
HAP_STD(machine,Times) {
    handle<Machine>(a);
    FILETIME idle{}, kernel{}, user{};
    if (!GetSystemTimes(&idle, &kernel, &user))
        return outcome("unavailable");
    return tag("sample", record({{"idle", natural(ticks(idle))}, {"kernel", natural(ticks(kernel))},
                                 {"user", natural(ticks(user))}}));
}
HAP_STD(machine,Usage) {
    handle<Machine>(a);
    return process_usage(GetCurrentProcess());
}
HAP_STD(machine,Limits) {
    handle<Machine>(a);
    BOOL assigned{};
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION job{};
    if (!IsProcessInJob(GetCurrentProcess(), nullptr, &assigned) ||
        (assigned && !QueryInformationJobObject(nullptr, JobObjectExtendedLimitInformation, &job, sizeof(job), nullptr)))
        return outcome("unavailable");
    auto& limits = job.BasicLimitInformation;
    return tag("job", record({{"assigned", flag(assigned != FALSE)}, {"flags", natural(limits.LimitFlags)},
        {"processBytes", natural(job.ProcessMemoryLimit)}, {"jobBytes", natural(job.JobMemoryLimit)},
        {"processes", natural(limits.ActiveProcessLimit)}}));
}
HAP_STD(machine,Processes) {
    handle<Machine>(a);
    NativeHandle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    PROCESSENTRY32W e{};
    e.dwSize = sizeof(e);
    if (!snapshot || !Process32FirstW(snapshot.value, &e))
        return outcome("unavailable");
    Cells entries;
    do {
        if (entries.size() >= 65536)
            return outcome("limit");
        entries.push_back(record({{"pid", natural(e.th32ProcessID)}, {"parent", natural(e.th32ParentProcessID)},
                                  {"threads", natural(e.cntThreads)}, {"name", text(narrow(e.szExeFile))}}));
    } while (Process32NextW(snapshot.value, &e));
    if (GetLastError() != ERROR_NO_MORE_FILES)
        return outcome("unavailable");
    return tag("processes", list(entries));
}
HAP_STD(machine,Power) {
    handle<Machine>(a);
    SYSTEM_POWER_STATUS p{};
    if (!GetSystemPowerStatus(&p))
        return outcome("unavailable");
    // Mincore.lib redirects unrelated desktop imports. Resolve this Windows
    // 10 clock only for power observations. Some desktop builds export
    // it directly from KernelBase without a Kernel32 forwarder.
    auto clock = std::bit_cast<decltype(&QueryInterruptTime)>(
        GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "QueryInterruptTime"));
    if (!clock) {
        if (auto base = GetModuleHandleW(L"kernelbase.dll"))
            clock = std::bit_cast<decltype(clock)>(GetProcAddress(base, "QueryInterruptTime"));
    }
    if (!clock)
        return outcome("unavailable");
    // Bracket the unbiased clock to exclude a tick crossing between calls.
    ULONGLONG before{}, elapsed{}, awake{};
    for (int attempt = 0; attempt < 4; ++attempt) {
        clock(&before);
        if (!QueryUnbiasedInterruptTime(&awake))
            return outcome("unavailable");
        clock(&elapsed);
        if (before == elapsed)
            break;
    }
    if (before != elapsed || elapsed < awake)
        return outcome("unavailable");
    return tag("power", record({{"elapsed", natural(elapsed)}, {"awake", natural(awake)},
                                {"line", natural(p.ACLineStatus)}, {"flags", natural(p.BatteryFlag)},
                                {"percent", natural(p.BatteryLifePercent)}, {"seconds", natural(p.BatteryLifeTime)}}));
}
// PnP instance identifiers are observations only. They are never opened as paths.
HAP_STD(machine,Usb) {
    handle<Machine>(a);
    constexpr ULONG filter = CM_GETIDLIST_FILTER_ENUMERATOR | CM_GETIDLIST_FILTER_PRESENT;
    wchar_t bus[] = L"USB";
    for (int attempt = 0; attempt < 3; ++attempt) {
        ULONG size{};
        if (CM_Get_Device_ID_List_SizeW(&size, bus, filter) != CR_SUCCESS)
            break;
        if (size > (1u << 20))
            return outcome("limit");
        std::vector<wchar_t> data(size + 1);
        auto result = CM_Get_Device_ID_ListW(bus, data.data(), size, filter);
        if (result == CR_BUFFER_SMALL)
            continue;
        if (result != CR_SUCCESS)
            break;
        Cells ids;
        for (auto id = data.data(); *id; id += std::wcslen(id) + 1) {
            if (ids.size() == 4096)
                return outcome("limit");
            ids.push_back(text(narrow(id)));
        }
        return tag("devices", list(ids));
    }
    return outcome("unavailable");
}
HAP_STD(machine,Drives) {
    handle<Machine>(a);
    DWORD mask = GetLogicalDrives();
    return mask ? tag("mask", natural(mask)) : outcome("unavailable");
}
HAP_STD(machine,Devices) {
    handle<Machine>(a);
    UINT n{};
    if (GetRawInputDeviceList(nullptr, &n, sizeof(RAWINPUTDEVICELIST)) != 0 || n > 4096)
        return outcome("unavailable");
    std::vector<RAWINPUTDEVICELIST> devices(n);
    auto got = GetRawInputDeviceList(devices.data(), &n, sizeof(RAWINPUTDEVICELIST));
    if (got > devices.size())
        return outcome("unavailable");
    Cells rows;
    for (size_t i = 0; i < got; ++i) {
        RID_DEVICE_INFO d{};
        UINT size = sizeof(d);
        d.cbSize = size;
        if (GetRawInputDeviceInfoW(devices[i].hDevice, RIDI_DEVICEINFO, &d, &size) == UINT(-1))
            return outcome("unavailable");
        auto info = d.dwType == RIM_TYPEHID
            ? record({{"vendor", natural(d.hid.dwVendorId)}, {"product", natural(d.hid.dwProductId)},
                      {"page", natural(d.hid.usUsagePage)}, {"usage", natural(d.hid.usUsage)}})
            : d.dwType == RIM_TYPEKEYBOARD ? record({{"keys", natural(d.keyboard.dwNumberOfKeysTotal)}})
                                           : record({{"buttons", natural(d.mouse.dwNumberOfButtons)}});
        rows.push_back(record({{"type", natural(d.dwType)}, {"capabilities", std::move(info)}}));
    }
    return tag("devices", boxed(rows));
}
HAP_STD(machine,Folders) {
    handle<Identity>(a);
    auto path = [](const KNOWNFOLDERID& id) {
        PWSTR raw{};
        auto hr = SHGetKnownFolderPath(id, KF_FLAG_DONT_VERIFY, nullptr, &raw);
        std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> guard(raw, CoTaskMemFree);
        return SUCCEEDED(hr) ? text(narrow(raw)) : text("");
    };
    return tag("folders", record({{"roaming", path(FOLDERID_RoamingAppData)},
                                  {"local", path(FOLDERID_LocalAppData)}}));
}

HAP_STD(machine,Identity) {
    handle<Identity>(a);
    NativeHandle token;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token.value))
        return outcome("unavailable");
    DWORD size{};
    GetTokenInformation(token.value, TokenUser, nullptr, 0, &size);
    std::vector<unsigned char> data(size);
    if (!GetTokenInformation(token.value, TokenUser, data.data(), size, &size))
        return outcome("unavailable");
    auto sid = reinterpret_cast<TOKEN_USER*>(data.data())->User.Sid;
    DWORD nameSize{}, domainSize{}, homeSize{};
    SID_NAME_USE type{};
    LookupAccountSidW(nullptr, sid, nullptr, &nameSize, nullptr, &domainSize, &type);
    GetUserProfileDirectoryW(token.value, nullptr, &homeSize);
    std::vector<wchar_t> name(nameSize), domain(domainSize + 1), home(homeSize);
    if (!nameSize || !homeSize ||
        !LookupAccountSidW(nullptr, sid, name.data(), &nameSize, domain.data(), &domainSize, &type) ||
        !GetUserProfileDirectoryW(token.value, home.data(), &homeSize))
        return outcome("unavailable");
    LPWSTR raw{};
    if (!ConvertSidToStringSidW(sid, &raw))
        return outcome("unavailable");
    std::unique_ptr<wchar_t, decltype(&LocalFree)> held(raw, LocalFree);
    return tag("user", record({{"name", text(narrow(name.data()))},
                               {"domain", text(narrow(domain.data()))},
                               {"sid", text(narrow(raw))},
                               {"home", text(narrow(home.data()))}}));
}
} // namespace hap::rt::lib

#include "platform/posix/time.hpp"
#include "standard/data/providers.hpp"
#include "standard/data/unicode.hpp"
#include "standard/security/grant.hpp"
#include "standard/system/machine.hpp"
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <pwd.h>
#include <sstream>
#include <sys/resource.h>
#include <sys/time.h>
#include <unistd.h>
#ifdef __APPLE__
#include <libproc.h>
#include <mach/mach.h>
#include <sys/mount.h>
#include <sys/sysctl.h>
#else
#include <dirent.h>
#include <mntent.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#endif

namespace hap::rt::lib {
namespace {
struct Identity final : Opaque {};
constexpr uint64_t ticks_per_second = 10000000;
#ifdef __aarch64__
constexpr unsigned process_arch = 12;
#else
constexpr unsigned process_arch = 9;
#endif
bool valid(std::string_view s) {
    return invalid_utf8(s) == s.npos;
}
uint64_t duration_ticks(timeval t) {
    return static_cast<uint64_t>(t.tv_sec) * ticks_per_second + static_cast<uint64_t>(t.tv_usec) * 10;
}
uint64_t cpu_ticks(uint64_t samples) {
    auto scale = static_cast<uint64_t>(sysconf(_SC_CLK_TCK));
    if (!scale)
        return 0;
    return samples / scale * ticks_per_second + (samples % scale * ticks_per_second) / scale;
}
struct User {
    std::string name, home;
    uid_t id = geteuid();
    bool read() {
        std::vector<char> data(16384);
        passwd entry{}, *result = nullptr;
        int code;
        while ((code = getpwuid_r(id, &entry, data.data(), data.size(), &result)) == ERANGE &&
               data.size() < (1u << 20))
            data.resize(data.size() * 2);
        if (code || !result || !entry.pw_name || !entry.pw_dir)
            return false;
        name = entry.pw_name;
        home = entry.pw_dir;
        return !name.empty() && !home.empty() && valid(name) && valid(home);
    }
};
std::string location(const char* key, const std::string& fallback) {
    const auto* value = std::getenv(key);
    return value && *value == '/' && valid(value) ? value : fallback;
}
#ifndef __APPLE__
std::optional<uint64_t> kib(const char* path, const char* key) {
    std::ifstream in(path);
    std::string row;
    while (std::getline(in, row)) {
        if (!row.starts_with(key))
            continue;
        std::istringstream parser(row);
        std::string label, unit;
        uint64_t value{};
        if (parser >> label >> value >> unit && unit == "kB")
            return value * 1024;
    }
    return {};
}
struct ProcessStat {
    std::string name;
    int64_t parent = 0, threads = 0;
    uint64_t start = 0;
    bool read(const std::string& pid) {
        std::ifstream input("/proc/" + pid + "/stat", std::ios::binary);
        std::string data{std::istreambuf_iterator<char>(input), {}};
        auto first = data.find('('), last = data.rfind(')');
        if (first == data.npos || last == data.npos || last <= first)
            return false;
        name = data.substr(first + 1, last - first - 1);
        if (!valid(name))
            name = "�";
        // comm can contain spaces, closing parentheses and newlines.
        std::istringstream fields(data.substr(last + 1));
        std::string word;
        if (!(fields >> word >> parent))
            return false;
        for (int i = 5; i < 20; ++i)
            fields >> word;
        return bool(fields >> threads >> word >> start);
    }
};
std::string control_group() {
    std::ifstream in("/proc/self/cgroup");
    std::string row;
    while (std::getline(in, row)) {
        if (!row.starts_with("0::/"))
            continue;
        auto group = row.substr(3);
        if (group.find("/../") != group.npos || group.ends_with("/.."))
            continue;
        std::string base = "/sys/fs/cgroup";
        if (std::ifstream(base + group + "/cgroup.procs"))
            return base + group;
        if (std::ifstream(base + "/cgroup.procs"))
            return base;
    }
    return {};
}
std::optional<uint64_t> bound(std::string path, const char* file) {
    std::optional<uint64_t> least;
    while (path.size() >= std::string_view("/sys/fs/cgroup").size()) {
        std::ifstream in(path + "/" + file);
        uint64_t value{};
        if (in >> value && (!least || value < *least))
            least = value;
        path.resize(path.rfind('/'));
    }
    return least;
}
#endif
} // namespace
HAP_GRANT(system) {
    bare(value);
    return resource(std::make_shared<Machine>());
}
HAP_GRANT(user) {
    bare(value);
    return resource(std::make_shared<Identity>());
}
HAP_STD(machine,Info){
    handle<Machine>(a);
    auto processors = sysconf(_SC_NPROCESSORS_ONLN), page = sysconf(_SC_PAGESIZE);
    if (processors < 1 || page < 1)
        return outcome("unavailable");
    unsigned arch = process_arch;
    uint64_t memory = 0, free = 0;
#ifdef __APPLE__
    constexpr auto platform = "macos";
    size_t bytes = sizeof(memory);
    if (sysctlbyname("hw.memsize", &memory, &bytes, nullptr, 0))
        return outcome("unavailable");
    int arm = 0;
    bytes = sizeof(arm);
    if (!sysctlbyname("hw.optional.arm64", &arm, &bytes, nullptr, 0) && arm)
        arch = 12;
    vm_statistics64_data_t vm{};
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    auto host = mach_host_self();
    auto status = host_statistics64(host, HOST_VM_INFO64, reinterpret_cast<host_info64_t>(&vm), &count);
    mach_port_deallocate(mach_task_self(), host);
    if (status != KERN_SUCCESS)
        return outcome("unavailable");
    free = (static_cast<uint64_t>(vm.free_count) + vm.inactive_count) * page;
#else
    constexpr auto platform = "linux";
    utsname host{};
    if (!uname(&host)) {
        std::string_view name(host.machine);
        arch = name == "x86_64" ? 9 : name == "aarch64" ? 12 : name.starts_with("arm") ? 5 : 65535;
    }
    struct sysinfo info{};
    if (sysinfo(&info))
        return outcome("unavailable");
    memory = static_cast<uint64_t>(info.totalram) * info.mem_unit;
    free =
        kib("/proc/meminfo", "MemAvailable:").value_or(static_cast<uint64_t>(info.freeram) * info.mem_unit);
#endif
    return tag("info", record({{"platform", text(platform)},
                               {"architecture", natural(arch)},
                               {"processArchitecture", natural(process_arch)},
                               {"cpuCount", natural(processors)},
                               {"pageSize", natural(page)},
                               {"memory", natural(memory)},
                               {"available", natural(std::min(memory, free))}}));
}
HAP_STD(machine,Clock){
    handle<Machine>(a);
    timespec wall{}, up{};
    uint64_t ticks{};
#ifdef __APPLE__
    constexpr auto clock = CLOCK_MONOTONIC_RAW;
#else
    constexpr auto clock = CLOCK_BOOTTIME;
#endif
    if (clock_gettime(CLOCK_REALTIME, &wall) || !host_ticks(wall.tv_sec, wall.tv_nsec, ticks) ||
        clock_gettime(clock, &up))
        return outcome("unavailable");
    return tag("clock", record({{"ticks", natural(ticks)},
                                {"uptimeMs",
                                 natural(static_cast<uint64_t>(up.tv_sec) * 1000 + up.tv_nsec / 1000000)}}));
}
HAP_STD(machine,Times){
    handle<Machine>(a);
    uint64_t idle = 0, user = 0, kernel = 0;
#ifdef __APPLE__
    host_cpu_load_info_data_t info{};
    mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
    auto host = mach_host_self();
    auto status = host_statistics(host, HOST_CPU_LOAD_INFO, reinterpret_cast<host_info_t>(&info), &count);
    mach_port_deallocate(mach_task_self(), host);
    if (status != KERN_SUCCESS)
        return outcome("unavailable");
    idle = info.cpu_ticks[CPU_STATE_IDLE];
    kernel = info.cpu_ticks[CPU_STATE_SYSTEM];
    user = static_cast<uint64_t>(info.cpu_ticks[CPU_STATE_USER]) + info.cpu_ticks[CPU_STATE_NICE];
#else
    std::ifstream in("/proc/stat");
    std::string cpu;
    uint64_t nice = 0, io = 0, irq = 0, soft = 0;
    if (!(in >> cpu >> user >> nice >> kernel >> idle >> io >> irq >> soft) || cpu != "cpu")
        return outcome("unavailable");
    user += nice;
    idle += io;
    kernel += irq + soft;
#endif
    return tag("sample", record({{"idle", natural(cpu_ticks(idle))},
                                 {"kernel", natural(cpu_ticks(kernel + idle))},
                                 {"user", natural(cpu_ticks(user))}}));
}
HAP_STD(machine,Usage){
    handle<Machine>(a);
    rusage data{};
    if (getrusage(RUSAGE_SELF, &data))
        return outcome("unavailable");
    uint64_t started = 0, peak = data.ru_maxrss, resident = 0, private_bytes = 0;
#ifdef __APPLE__
    proc_taskallinfo info{};
    if (proc_pidinfo(getpid(), PROC_PIDTASKALLINFO, 0, &info, sizeof(info)) != sizeof(info) ||
        !host_ticks(info.pbsd.pbi_start_tvsec, info.pbsd.pbi_start_tvusec * 1000, started))
        return outcome("unavailable");
    resident = info.ptinfo.pti_resident_size;
    task_vm_info_data_t vm{};
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&vm), &count) != KERN_SUCCESS)
        return outcome("unavailable");
    private_bytes = vm.phys_footprint;
#else
    ProcessStat info;
    timespec wall{}, up{};
    if (!info.read("self") || clock_gettime(CLOCK_REALTIME, &wall) || clock_gettime(CLOCK_BOOTTIME, &up) ||
        !host_ticks(wall.tv_sec - up.tv_sec, wall.tv_nsec - up.tv_nsec, started))
        return outcome("unavailable");
    started += cpu_ticks(info.start);
    peak *= 1024;
    auto rss = kib("/proc/self/status", "VmRSS:");
    auto anon = kib("/proc/self/status", "RssAnon:");
    if (!rss || !anon)
        return outcome("unavailable");
    resident = *rss;
    private_bytes = *anon;
#endif
    return tag("usage", record({{"pid", natural(getpid())},
                                {"started", natural(started)},
                                {"kernel", natural(duration_ticks(data.ru_stime))},
                                {"user", natural(duration_ticks(data.ru_utime))},
                                {"resident", natural(resident)},
                                {"peakResident", natural(peak)},
                                {"privateBytes", natural(private_bytes)}}));
}
HAP_STD(machine,Limits){
    handle<Machine>(a);
    std::optional<uint64_t> per_process, memory, pids;
    rlimit limit{};
    if (!getrlimit(RLIMIT_AS, &limit) && limit.rlim_cur != RLIM_INFINITY)
        per_process = limit.rlim_cur;
    bool assigned = per_process.has_value();
#ifndef __APPLE__
    auto group = control_group();
    if (!group.empty()) {
        memory = bound(group, "memory.max");
        pids = bound(group, "pids.max");
        assigned = true;
    }
#endif
    auto flags = (per_process ? 256 : 0) | (memory ? 512 : 0) | (pids ? 8 : 0);
    return tag("job", record({{"assigned", flag(assigned)},
                              {"flags", natural(flags)},
                              {"processBytes", natural(per_process.value_or(0))},
                              {"jobBytes", natural(memory.value_or(0))},
                              {"processes", natural(pids.value_or(0))}}));
}
HAP_STD(machine,Processes){
    handle<Machine>(a);
    Cells rows;
    auto put = [&](uint64_t pid, uint64_t parent, uint64_t threads, std::string name) {
        if (!valid(name))
            name = "�";
        rows.push_back(record({{"pid", natural(pid)},
                               {"parent", natural(parent)},
                               {"threads", natural(threads)},
                               {"name", text(std::move(name))}}));
    };
#ifdef __APPLE__
    std::vector<pid_t> ids(65537);
    auto n = proc_listallpids(ids.data(), static_cast<int>(ids.size() * sizeof(pid_t)));
    if (n <= 0)
        return outcome("unavailable");
    if (n > 65536)
        return outcome("limit");
    for (int i = 0; i < n; ++i) {
        proc_taskallinfo info{};
        if (ids[i] <= 0 || proc_pidinfo(ids[i], PROC_PIDTASKALLINFO, 0, &info, sizeof(info)) != sizeof(info))
            continue;
        put(ids[i], info.pbsd.pbi_ppid, info.ptinfo.pti_threadnum,
            info.pbsd.pbi_name[0] ? info.pbsd.pbi_name : info.pbsd.pbi_comm);
    }
#else
    auto close_dir = [](DIR* dir) { closedir(dir); };
    std::unique_ptr<DIR, decltype(close_dir)> dir(opendir("/proc"), close_dir);
    if (!dir)
        return outcome("unavailable");
    while (auto* entry = readdir(dir.get())) {
        std::string name(entry->d_name);
        unsigned pid{};
        auto end = name.data() + name.size();
        auto parsed = std::from_chars(name.data(), end, pid);
        if (parsed.ec != std::errc{} || parsed.ptr != end)
            continue;
        ProcessStat info;
        if (!info.read(name) || info.parent < 0 || info.threads < 0)
            continue;
        if (rows.size() >= 65536)
            return outcome("limit");
        put(pid, info.parent, info.threads, std::move(info.name));
    }
#endif
    return tag("processes", list(rows));
}
HAP_STD(machine,Drives){
    handle<Machine>(a);
    Strings paths;
#ifdef __APPLE__
    struct statfs* mounts = nullptr;
    auto count = getmntinfo(&mounts, MNT_NOWAIT);
    if (count <= 0)
        return outcome("unavailable");
    for (int i = 0; i < count; ++i)
        if (valid(mounts[i].f_mntonname))
            paths.emplace_back(mounts[i].f_mntonname);
#else
    std::unique_ptr<FILE, decltype(&endmntent)> table(setmntent("/proc/self/mounts", "r"), endmntent);
    if (!table)
        return outcome("unavailable");
    mntent entry{};
    std::vector<char> buffer(65536);
    while (auto* item = getmntent_r(table.get(), &entry, buffer.data(), static_cast<int>(buffer.size()))) {
        if (paths.size() >= 65536)
            return outcome("limit");
        if (valid(item->mnt_dir))
            paths.emplace_back(item->mnt_dir);
    }
#endif
    return tag("paths", texts(std::move(paths)));
}
HAP_STD(machine,Identity){
    handle<Identity>(a);
    User user;
    if (!user.read())
        return outcome("unavailable");
    return tag("user", record({{"name", text(user.name)},
                               {"domain", text("")},
                               {"sid", text("uid:" + std::to_string(user.id))},
                               {"home", text(user.home)}}));
}
HAP_STD(machine,Folders){
    handle<Identity>(a);
    User user;
    if (!user.read())
        return outcome("unavailable");
#ifdef __APPLE__
    auto config = user.home + "/Library/Preferences", data = user.home + "/Library/Application Support",
         cache = user.home + "/Library/Caches";
    auto runtime = location("TMPDIR", "/tmp");
#else
    auto config = location("XDG_CONFIG_HOME", user.home + "/.config");
    auto data = location("XDG_DATA_HOME", user.home + "/.local/share");
    auto cache = location("XDG_CACHE_HOME", user.home + "/.cache");
    auto runtime = location("XDG_RUNTIME_DIR", "/run/user/" + std::to_string(user.id));
#endif
    return tag("directories", record({{"config", text(config)},
                                      {"data", text(data)},
                                      {"cache", text(cache)},
                                      {"runtime", text(runtime)}}));
}
} // namespace hap::rt::lib

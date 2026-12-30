#pragma once
#include <sys/types.h>
#include <sys/sysctl.h>
#include <unistd.h>
#include <cerrno>
#include <system_error>
#ifdef __x86_64__
#include "probe_x64.hpp"
#endif

namespace hap::host {
// macOS reports a system-wide ISA contract. Its affinity policies are
// scheduling hints, so no thread-local binding is assumed here.
inline uint64_t hardware_property(const char* key) {
    uint64_t value = 0;
    size_t size = sizeof(value);
    if (sysctlbyname(key, &value, &size, nullptr, 0) || (size != 4 && size != 8))
        return 0;
    return value;
}
inline uint64_t allowed() {
    const auto logical = hardware_property("hw.logicalcpu");
    if (!logical || logical > 64)
        throw std::runtime_error("unsupported macOS logical CPU count");
    return UINT64_MAX >> (64 - logical);
}
inline unsigned logical_cpus(uint64_t mask) {
    return static_cast<unsigned>(std::popcount(mask));
}
inline Host inspect() {
#ifdef __x86_64__
    int translated = 0;
    size_t size = sizeof(translated);
    if (sysctlbyname("sysctl.proc_translated", &translated, &size, nullptr, 0) && errno != ENOENT)
        throw std::system_error(errno, std::generic_category(), "inspect native execution");
    if (translated)
        throw std::runtime_error("use the native Apple Silicon compiler on this Mac");
    return {allowed(),
            this_cpu(hardware_property("hw.optional.avx1_0"), hardware_property("hw.optional.avx2_0"),
                     hardware_property("hw.optional.avx512f"))};
#else
    return {allowed(), {}};
#endif
}
inline Topology topology(uint64_t) {
    auto property = [](const char* name) {
        const auto n = hardware_property(name);
        return n > UINT32_MAX ? 0u : static_cast<unsigned>(n);
    };
    return {property("hw.physicalcpu"), 1, property("hw.l2cachesize"), property("hw.l3cachesize"),
            property("hw.l1dcachesize")};
}
inline long page_bytes() {
    return sysconf(_SC_PAGESIZE);
}
} // namespace hap::host

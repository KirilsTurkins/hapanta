#pragma once

#include "common/device/windows.hpp"
#include <array>
#include <cstddef>

namespace hap::device::intel {
// Only the documented Level Zero 1.0 entry points and structures used by
// this adapter. Handles are borrowed. Device identity is a target property,
// never a process-local ordinal persisted by the compiler.
using Handle = void*;
struct Selection {
    Handle driver{}, device{};
    uint32_t queue{};
};
struct Properties {
    uint32_t tag = 3;
    void* next{};
    uint32_t type, vendor, chip, flags, subdevice, clock;
    uint64_t max_allocation;
    uint32_t contexts, priority, threads, simd, units, subslices, slices;
    uint64_t timer_resolution;
    uint32_t timestamp_bits, kernel_timestamp_bits;
    uint8_t uuid[16];
    char name[256];
};
static_assert(offsetof(Properties, uuid) == 96 && sizeof(Properties) == 368);
struct Queues {
    uint32_t tag = 6;
    void* next{};
    uint32_t flags;
    size_t max_pattern;
    uint32_t count;
};

class Driver : public DriverLibrary {
  public:
    Driver() : DriverLibrary(L"ze_loader.dll") {}
    Selection select() const noexcept {
        const auto init = entry<uint32_t>("zeInit");
        const auto drivers = entry<uint32_t*, Handle*>("zeDriverGet");
        const auto devices = entry<Handle, uint32_t*, Handle*>("zeDeviceGet");
        const auto properties = entry<Handle, Properties*>("zeDeviceGetProperties");
        const auto groups = entry<Handle, uint32_t*, Queues*>("zeDeviceGetCommandQueueGroupProperties");
        if (!init || !drivers || !devices || !properties || !groups || init(1))
            return {};
        std::array<Handle, 16> roots{}, ids{};
        uint32_t n = 0;
        if (drivers(&n, nullptr) || !n || n > roots.size() || drivers(&n, roots.data()) || n > roots.size())
            return {};
        for (uint32_t i = 0; i < n; ++i) {
            uint32_t count = 0;
            if (devices(roots[i], &count, nullptr) || !count || count > ids.size() ||
                devices(roots[i], &count, ids.data()) || count > ids.size())
                continue;
            for (uint32_t j = 0; j < count; ++j) {
                Properties p{};
                if (properties(ids[j], &p) || p.type != 1 || p.vendor != 0x8086 || p.chip != 0x9a60 ||
                    p.simd != 8 || p.max_allocation < staging_bytes)
                    continue;
                uint32_t queues = 0;
                std::array<Queues, 16> group{};
                if (groups(ids[j], &queues, nullptr) || !queues || queues > group.size() ||
                    groups(ids[j], &queues, group.data()) || queues > group.size())
                    continue;
                for (uint32_t k = 0; k < queues; ++k)
                    if ((group[k].flags & 1) && group[k].count && group[k].max_pattern >= 4)
                        return {roots[i], ids[j], k};
            }
        }
        return {};
    }
};
inline const Driver& driver() {
    static const Driver object;
    return object;
}
} // namespace hap::device::intel

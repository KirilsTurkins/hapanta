#pragma once
// Compiled at the Windows x64 platform minimum. Do not enable /arch:AVX here.
#if !defined(_M_X64) || !defined(_WIN64)
#error The first backend requires a native Windows x64 host.
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <intrin.h>

namespace hap::host {
inline Features this_cpu() {
    int r[4]{};
    __cpuid(r, 0);
    const int max_leaf = r[0];
    if (max_leaf < 1)
        throw std::runtime_error("missing CPUID feature leaf");
    __cpuidex(r, 1, 0);
    const auto flags = static_cast<unsigned>(r[2]);
    // Never execute XGETBV unless XSAVE and OSXSAVE were both reported.
    const auto xcr0 = (flags & (3u << 26)) == (3u << 26) ? _xgetbv(0) : 0;
    unsigned extended = 0;
    if (max_leaf >= 7) {
        __cpuidex(r, 7, 0);
        extended = static_cast<unsigned>(r[1]);
    }
    return decode(flags, extended, xcr0, IsProcessorFeaturePresent(PF_AVX_INSTRUCTIONS_AVAILABLE) != 0,
                  IsProcessorFeaturePresent(PF_AVX2_INSTRUCTIONS_AVAILABLE) != 0,
                  IsProcessorFeaturePresent(PF_AVX512F_INSTRUCTIONS_AVAILABLE) != 0);
}

inline DWORD_PTR allowed() {
    SYSTEM_INFO info{};
    GetNativeSystemInfo(&info);
    if (info.wProcessorArchitecture != PROCESSOR_ARCHITECTURE_AMD64 || GetActiveProcessorGroupCount() != 1)
        throw std::runtime_error("expected native x64 with one processor group");
    DWORD_PTR process = 0, system = 0;
    if (!GetProcessAffinityMask(GetCurrentProcess(), &process, &system) || !process)
        throw std::runtime_error("cannot establish process CPU set");
    return process;
}

inline Host inspect() {
    const auto mask = allowed();
    Features common{true, true, true, true, true, true};
    HANDLE thread = GetCurrentThread();
    for (DWORD_PTR bits = mask; bits; bits &= bits - 1) {
        const DWORD_PTR bit = bits & (~bits + 1);
        const auto old = SetThreadAffinityMask(thread, bit);
        if (!old)
            throw std::runtime_error("cannot inspect an eligible CPU");
        try {
            if (GetCurrentProcessorNumber() != static_cast<DWORD>(std::countr_zero(bit)))
                throw std::runtime_error("unexpected probe placement");
            common = intersect(common, this_cpu());
        } catch (...) {
            SetThreadAffinityMask(thread, old);
            throw;
        }
        if (!SetThreadAffinityMask(thread, old))
            throw std::runtime_error("cannot restore probe affinity");
    }
    if (allowed() != mask)
        throw std::runtime_error("CPU set changed during detection");
    return {mask, common};
}

inline Topology topology(DWORD_PTR mask) {
    Topology result;
    DWORD bytes = 0;
    GetLogicalProcessorInformation(nullptr, &bytes);
    if (!bytes || bytes % sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION))
        return result;
    std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> rows(bytes / sizeof(rows[0]));
    if (!GetLogicalProcessorInformation(rows.data(), &bytes))
        return result;
    rows.resize(bytes / sizeof(rows[0]));
    for (const auto& row : rows) {
        if (!(mask & row.ProcessorMask))
            continue;
        if (row.Relationship == RelationProcessorCore)
            ++result.cores;
        if (row.Relationship == RelationNumaNode)
            ++result.nodes;
        if (row.Relationship == RelationCache) {
            // Use the smallest visible data cache for schedules that
            // expect all three arrays to stay on the executing core.
            if (row.Cache.Level == 1 && (row.Cache.Type == CacheData || row.Cache.Type == CacheUnified) &&
                row.Cache.Size && (!result.l1_data || result.l1_data > row.Cache.Size))
                result.l1_data = row.Cache.Size;
            if (row.Cache.Level == 2)
                result.l2 = std::max<uint32_t>(result.l2, row.Cache.Size);
            if (row.Cache.Level == 3)
                result.l3 = std::max<uint32_t>(result.l3, row.Cache.Size);
        }
    }
    return result;
}

inline unsigned logical_cpus(uint64_t mask) {
    return std::popcount(mask);
}
inline unsigned page_bytes() {
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    return info.dwPageSize;
}
} // namespace hap::host

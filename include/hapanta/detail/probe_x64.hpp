#pragma once
#include <cpuid.h>
#include <xmmintrin.h>

namespace hap::host {
// An x64 instruction needs both the CPUID capability and the OS-managed
// register state. The caller can further restrict each instruction set.
inline Features this_cpu(bool avx = true, bool avx2 = true, bool wide = true) {
    const auto maximum = __get_cpuid_max(0, nullptr);
    if (maximum < 1)
        throw std::runtime_error("missing CPUID feature leaf");
    unsigned a, b, flags, d;
    __cpuid_count(1, 0, a, b, flags, d);
    uint64_t state = 0;
    if ((flags & (3u << 26)) == (3u << 26)) {
        unsigned lo, hi;
        __asm__ volatile("xgetbv" : "=a"(lo), "=d"(hi) : "c"(0));
        state = (uint64_t(hi) << 32) | lo;
    }
    unsigned extended = 0;
    if (maximum >= 7)
        __cpuid_count(7, 0, a, extended, b, d);
    return decode(flags, extended, state, avx, avx2, wide);
}
} // namespace hap::host

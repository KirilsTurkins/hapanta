#pragma once

#include <algorithm>
#include <bit>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace hap::host {
struct Features {
    bool avx;
    bool avx2;
    bool fma;
    bool avx512f;
    bool avx512vl;
    bool popcnt;
};

// The complete usable feature set, independent of which instructions
// this particular program used or which diagnostic ceiling was selected.
inline unsigned feature_mask(Features f) {
#if defined(__aarch64__)
    // Native AArch64 has a distinct feature domain and 128-bit SIMD.
    (void)f;
    return 1u << 6;
#else
    return (f.avx ? 1u : 0u) | (f.avx2 ? 2u : 0u) | (f.fma ? 4u : 0u) | (f.avx512f ? 8u : 0u) |
           (f.avx512vl ? 16u : 0u) | (f.popcnt ? 32u : 0u);
#endif
}

inline Features intersect(Features a, Features b) {
    return {a.avx && b.avx,         a.avx2 && b.avx2,         a.fma && b.fma,
            a.avx512f && b.avx512f, a.avx512vl && b.avx512vl, a.popcnt && b.popcnt};
}

inline Features decode(unsigned leaf1, unsigned leaf7, uint64_t xcr0, bool os_avx, bool os_avx2,
                       bool os_avx512f) {
    constexpr unsigned required = (1u << 26) | (1u << 27) | (1u << 28);
    const bool avx = os_avx && (leaf1 & required) == required && (xcr0 & 6) == 6;
    const bool zmm = (xcr0 & 0xe6) == 0xe6;
    const bool wide = avx && zmm && os_avx512f && (leaf7 & (1u << 16));
    return {avx,  avx && os_avx2 && (leaf7 & (1u << 5)), avx && (leaf1 & (1u << 12)),
            wide, wide && (leaf7 & (1u << 31)),          (leaf1 & (1u << 23)) != 0};
}

struct Host {
    uint64_t mask;
    Features features;
    unsigned lanes() const {
        return features.avx512f ? 16u : features.avx ? 8u : 4u;
    }
};

// Scheduling hints never grant permission to emit an instruction.
struct Topology {
    unsigned cores = 0, nodes = 0;
    uint32_t l2 = 0, l3 = 0, l1_data = 0;
};

} // namespace hap::host

#if defined(_WIN64)
#include "probe_windows.hpp"
#elif defined(__APPLE__)
#include "probe_macos.hpp"
#elif defined(__linux__) && defined(__x86_64__)
#include "probe_linux.hpp"
#else
#error Hapanta requires a supported native host.
#endif

namespace hap::host {
inline void report(Host h) {
#ifdef __aarch64__
    std::cout << "Eligible logical CPUs: " << logical_cpus(h.mask) << "  ARM64 NEON=1\n";
#else
    std::cout << "Eligible logical CPUs: " << logical_cpus(h.mask) << "  AVX=" << h.features.avx
              << "  AVX2=" << h.features.avx2 << "  FMA=" << h.features.fma
              << "  AVX512F=" << h.features.avx512f << "  AVX512VL=" << h.features.avx512vl
              << "  POPCNT=" << h.features.popcnt << '\n';
#endif
    const auto t = topology(h.mask);
    std::cout << "Visible cores=" << t.cores << "  NUMA nodes=" << t.nodes
              << "  smallest L1 data (KiB, 0 if unknown)=" << t.l1_data / 1024
              << "  largest L2/L3 (KiB, 0 if unknown)=" << t.l2 / 1024 << "/" << t.l3 / 1024 << '\n';
    std::cout << "Page bytes=" << page_bytes() << "  f32 lanes=" << h.lanes() << '\n';
}
} // namespace hap::host

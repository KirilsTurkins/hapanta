#pragma once

#include "probe_x64.hpp"
#include <sched.h>
#include <unistd.h>

#include <array>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <set>
#include <utility>
#include <string>

namespace hap::host {
// Preserve the full allowed CPU set in the receipt. The fixed profile
// field still holds the low 64 bits for hosts with a single group.
using CpuSet = std::array<uint8_t, CPU_SETSIZE / 8>;
inline CpuSet domain() {
    cpu_set_t set;
    CPU_ZERO(&set);
    if (sched_getaffinity(0, sizeof(set), &set) != 0 || !CPU_COUNT(&set))
        throw std::runtime_error("cannot establish the thread CPU set");
    CpuSet result{};
    for (unsigned i = 0; i < CPU_SETSIZE; ++i)
        if (CPU_ISSET(i, &set))
            result[i / 8] |= static_cast<uint8_t>(1u << (i % 8));
    return result;
}
inline uint64_t low_mask(const CpuSet& set) {
    uint64_t bits{};
    std::memcpy(&bits, set.data(), sizeof(bits));
    return bits ? bits : UINT64_MAX;
}
inline uint64_t allowed() {
    return low_mask(domain());
}
inline unsigned logical_cpus(uint64_t) {
    unsigned cpus = 0;
    for (auto byte : domain())
        cpus += std::popcount(byte);
    return cpus;
}

inline Host inspect() {
    const auto initial = domain();
    cpu_set_t original;
    CPU_ZERO(&original);
    for (unsigned i = 0; i < CPU_SETSIZE; ++i)
        if (initial[i / 8] & (1u << (i % 8)))
            CPU_SET(i, &original);
    Features common{true, true, true, true, true, true};
    try {
        for (unsigned cpu = 0; cpu < CPU_SETSIZE; ++cpu) {
            if (!CPU_ISSET(cpu, &original))
                continue;
            cpu_set_t one;
            CPU_ZERO(&one);
            CPU_SET(cpu, &one);
            if (sched_setaffinity(0, sizeof(one), &one) || sched_getcpu() != static_cast<int>(cpu))
                throw std::runtime_error("cannot inspect an eligible CPU");
            common = intersect(common, this_cpu());
        }
    } catch (...) {
        if (sched_setaffinity(0, sizeof(original), &original))
            throw std::runtime_error("cannot restore probe affinity");
        throw;
    }
    if (sched_setaffinity(0, sizeof(original), &original) || domain() != initial)
        throw std::runtime_error("CPU set changed during detection");
    return {low_mask(initial), common};
}

inline Topology topology(uint64_t) {
    const auto set = domain();
    Topology result;
    std::set<std::pair<int, int>> cores;
    std::set<std::string> nodes;
    for (unsigned i = 0; i < CPU_SETSIZE; ++i) {
        if (!(set[i / 8] & (1u << (i % 8))))
            continue;
        const auto dir = "/sys/devices/system/cpu/cpu" + std::to_string(i) + "/";
        int socket, core;
        if ((std::ifstream(dir + "topology/physical_package_id") >> socket) &&
            (std::ifstream(dir + "topology/core_id") >> core)) {
            cores.emplace(socket, core);
        }
        std::error_code error;
        for (auto it = std::filesystem::directory_iterator(dir, error);
             !error && it != std::filesystem::directory_iterator{}; it.increment(error)) {
            const auto leaf = it->path().filename().string();
            if (leaf.starts_with("node") && leaf.size() > 4 &&
                leaf.find_first_not_of("0123456789", 4) == leaf.npos)
                nodes.insert(leaf);
        }
        // Cache sizes are scheduling hints only. sysfs may be hidden
        // in containers, in which case we keep conservative defaults.
        for (unsigned index = 0; index != 16; ++index) {
            const auto base = dir + "cache/index" + std::to_string(index) + "/";
            unsigned level, size;
            std::string type;
            if (!(std::ifstream(base + "level") >> level))
                break;
            if (!(std::ifstream(base + "type") >> type) || (type != "Data" && type != "Unified"))
                continue;
            std::ifstream input(base + "size");
            if (!(input >> size))
                continue;
            const auto unit = input.get();
            const auto multiplier = unit == 'K' ? 1024u : unit == 'M' ? 1024u * 1024 : 1u;
            if (!size || size > UINT32_MAX / multiplier)
                continue;
            size *= multiplier;
            if (level == 1 && (!result.l1_data || result.l1_data > size))
                result.l1_data = size;
            if (level == 2)
                result.l2 = std::max(result.l2, size);
            if (level == 3)
                result.l3 = std::max(result.l3, size);
        }
    }
    result.cores = static_cast<unsigned>(cores.size());
    result.nodes = static_cast<unsigned>(nodes.size());
    return result;
}

inline long page_bytes() {
    return sysconf(_SC_PAGESIZE);
}
} // namespace hap::host

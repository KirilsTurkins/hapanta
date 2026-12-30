#pragma once

#include "ir/program.hpp"
#include "common/device/targets.hpp"
#include "object/image.hpp"

#include <span>

namespace hap::machine {
struct Target {
    uint64_t affinity;
    bool avx, avx2;
    bool scalar;
    bool avx512f, avx512vl, fma, popcnt;
    std::span<const uint8_t> receipt;
    unsigned l2_bytes = 0, l3_bytes = 0, l1_data_bytes = 0;
    unsigned host_features = 0;
};
struct Report {
    size_t code_bytes = 0;
    device::Targets gpu_targets{};
    bool avx = false, avx2 = false, avx512f = false, avx512vl = false, fma = false, popcnt = false;
    size_t neon_kernels = 0;
    std::vector<std::string> details;
};
class LocalMachine;
// All architectures publish the same installation contract. Only the
// selected backend can emit instructions for the native target.
obj::Image emit(const ir::Program& program, const LocalMachine& machine, Report& report, bool managed = false,
                device::Mode device_mode = device::Mode::automatic);
} // namespace hap::machine

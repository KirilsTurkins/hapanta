#pragma once

#include "common/device/turing.hpp"
#include "gpu/program.hpp"
#include "object/image.hpp"

namespace hap::gpu::nvidia {
struct Code {
    obj::Bytes text;
    uint32_t early_exit, exit, registers;
    uint32_t arity;
};
using device::turing::max_sources;
using device::turing::register_limit;
bool supports(const Map&) noexcept;
Code turing(const Map&);
obj::Bytes cubin(const Code&);
} // namespace hap::gpu::nvidia

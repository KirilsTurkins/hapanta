#pragma once

#include "gpu/program.hpp"
#include "object/image.hpp"

namespace hap::gpu::intel {
obj::Bytes xe_lp(const Map&);
obj::Bytes zebin(const obj::Bytes& code, uint32_t arity);
} // namespace hap::gpu::intel

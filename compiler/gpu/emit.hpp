#pragma once

#include "gpu/program.hpp"
#include "common/device/targets.hpp"
#include "object/image.hpp"

#include <functional>

namespace hap::gpu {
// The local host backend can emit a vector loop for the same graph.
// A zero return leaves the ordinary host implementation in place.
using HostEmitter = std::function<unsigned(const std::string&, const Map&)>;
// Called only after reachability pruning, when materializing native
// objects for this execution domain. No driver use in HIR publication.
device::Targets emit(obj::Image&, std::span<const Kernel>, device::Mode, unsigned vector_bytes,
                     std::vector<std::string>& details, const HostEmitter&);
} // namespace hap::gpu

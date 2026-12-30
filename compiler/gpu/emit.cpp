#include "gpu/emit.hpp"

#include "common/device/select.hpp"
#include "gpu/intel/target.hpp"
#include "gpu/nvidia/target.hpp"

#include <algorithm>

namespace hap::gpu {
namespace {
// Values describe one element, independent of the array length or scalar
// extension. A permutation on Intel consumes several native operations.
device::Work describe(const Map& map, device::Target target, unsigned vector_bytes) {
    unsigned cpu = 0, gpu = 0;
    for (const auto& step : map.steps) {
        const bool product = step.op == Op::multiply || step.op == Op::fmul;
        const bool swizzle = step.op == Op::permute;
        const bool byte_product = map.lane == Lane::byte && step.op == Op::multiply;
        cpu += byte_product ? 7 : product ? 3 : swizzle ? 2 : 1;
        gpu += swizzle && target == device::Target::xe_lp ? 7 : product ? 2 : 1;
    }
    const unsigned width = map.lane == Lane::byte ? 1 : 4;
    return {static_cast<uint8_t>(map.steps.size()), static_cast<uint8_t>(cpu), static_cast<uint8_t>(gpu),
            static_cast<uint8_t>(std::max(1u, vector_bytes / width))};
}
} // namespace
device::Targets emit(obj::Image& image, std::span<const Kernel> kernels, device::Mode mode,
                     unsigned vector_bytes, std::vector<std::string>& details, const HostEmitter& host) {
    using device::Target;
    if (kernels.empty())
        return {};
    device::Selection selector{device::Visible{}};
    auto& data = image[obj::Area::data].bytes;
    for (const auto& kernel : kernels) {
        if (!valid(kernel.variants))
            throw std::logic_error("invalid GPU specializations");
        // Emit any pooled CPU constants before opening the contiguous
        // device specialization table. Its relative offsets exclude them.
        const auto label_for = [&](const Map& map) {
            return kernel.symbol + "$host" + std::to_string(static_cast<unsigned>(map.lane));
        };
        std::array<unsigned, device::lane_count> widths{};
        std::vector<Map> graphs;
        graphs.reserve(kernel.variants.size());
        for (const auto& original : kernel.variants) {
            const auto& map = graphs.emplace_back(simplify(original));
            widths[static_cast<size_t>(map.lane)] = host(label_for(map), map);
        }
        while (data.size() % 8)
            data.push_back(0);
        image.define(kernel.symbol, obj::Area::data);
        const bool turing = std::ranges::all_of(graphs, nvidia::supports);
        const auto local = selector.choose(turing);
        for (size_t i = 0; i < graphs.size(); ++i) {
            const auto& map = graphs[i];
            const auto& original = kernel.variants[i];
            obj::Bytes module;
            if (local == Target::sm75)
                module = nvidia::cubin(nvidia::turing(map));
            else if (local == Target::xe_lp)
                module = intel::zebin(intel::xe_lp(map), map.arity);

            const auto limit = *input_limit(original);
            const auto offset = (sizeof(device::Image) + module.size() + 7) & ~size_t{7};
            if (module.size() > 65536)
                throw std::logic_error("GPU specialization is too large");
            obj::put32(data, device::format);
            obj::put32(data, static_cast<uint32_t>(local));
            obj::put32(data, static_cast<uint32_t>(map.lane));
            obj::put32(data, obj::checked(module.size()));
            obj::put32(data, static_cast<uint32_t>(mode));
            obj::put32(data, map.arity);
            obj::put32(data, limit);
            obj::put32(data, i + 1 == graphs.size() ? 0 : obj::checked(offset));
            const auto host_bytes = widths[static_cast<size_t>(map.lane)];
            auto work = describe(map, local, host_bytes ? host_bytes : vector_bytes);
            if (!host_bytes)
                work.cpu = describe(original, local, vector_bytes).cpu;
            data.insert(data.end(), {work.steps, work.cpu, work.gpu, work.lanes});
            if (host_bytes)
                image.reference(obj::Area::data, label_for(map), obj::Fixup::rel32);
            else
                obj::put32(data, 0);
            data.insert(data.end(), module.begin(), module.end());
            while (data.size() % 8)
                data.push_back(0);
            auto label = "GPU " + kernel.symbol + "  " + std::string(kind(map.lane)) + "  ";
            if (map.steps.size() != original.steps.size())
                label += (map.lane == Lane::rgba ? "channels " : "affine ") +
                         std::to_string(original.steps.size()) + " to " + std::to_string(map.steps.size()) +
                         " steps  ";
            if (host_bytes)
                label += "host SIMD " + std::to_string(host_bytes * 8) + "  ";
            if (module.empty()) {
                details.push_back(label + (turing ? "CPU fallback (no compatible execution adapter)"
                                                  : "CPU fallback (GPU input or register limit)"));
            } else {
                label += device::description(local);
                label += local == Target::sm75 ? " SASS  " : " EU ISA  ";
                label += std::to_string(module.size()) + " bytes  " + std::to_string(map.steps.size()) +
                         " fused operations  " +
                         (map.arity == 1   ? "monad"
                          : map.arity == 2 ? "dyad"
                                           : std::to_string(map.arity) + " inputs");
                if (signed_lane(map.lane))
                    label += "  input magnitude <= " + std::to_string(limit);
                details.push_back(label + "  CPU fallback  " +
                                  (mode == device::Mode::probe ? "developer probe" : "adaptive placement") +
                                  "  work CPU " + std::to_string(work.cpu) + " GPU " +
                                  std::to_string(work.gpu));
            }
        }
    }
    return selector.selected;
}
} // namespace hap::gpu

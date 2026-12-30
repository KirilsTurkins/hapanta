#pragma once

#include "common/device/host.hpp"
#include "device/execute.hpp"

#include <array>
#include <bit>
#include <cstring>

namespace hap::device {
// The local linker resolves this displacement to a leaf in the same
// read-only image. No runtime assembly, data execution or allocation.
inline Status host_map(const Image& image, Inputs inputs, void* output, size_t count) noexcept {
    const unsigned unit = image.lane == Lane::byte ? 1 : 4;
    const auto width = static_cast<size_t>(image.work.lanes) * unit;
    if (!image.cpu_offset || (width != 32 && width != max_vector_bytes) || inputs.size() != image.arity ||
        inputs.empty() || inputs.size() > max_inputs || !count || count > SIZE_MAX / unit || !output)
        return Status::rejected;
    const size_t bytes = count * unit;
    const auto pc = reinterpret_cast<intptr_t>(&image + 1) + image.cpu_offset;
    const auto entry = std::bit_cast<HostEntry>(pc);

    using Vector = std::array<unsigned char, max_vector_bytes>;
    std::array<Vector, max_inputs> scratch;
    std::array<HostInput, max_inputs> sources;
    for (size_t i = 0; i < inputs.size(); ++i) {
        const auto src = inputs[i];
        if (!src.data || (src.broadcast && inputs.size() == 1))
            return Status::rejected;
        if (src.broadcast) {
            // One splat for the whole loop, including the overlapped tail.
            if (unit == 1)
                std::memset(scratch[i].data(), *static_cast<const unsigned char*>(src.data), width);
            else {
                uint32_t word;
                std::memcpy(&word, src.data, 4);
                for (size_t j = 0; j < width; j += 4)
                    std::memcpy(scratch[i].data() + j, &word, 4);
            }
            sources[i] = {scratch[i].data(), 0};
        } else if (bytes < width) {
            // No vector load may cross the physical end of an input.
            std::memcpy(scratch[i].data(), src.data, bytes);
            std::memset(scratch[i].data() + bytes, 0, width - bytes);
            sources[i] = {scratch[i].data(), SIZE_MAX};
        } else
            sources[i] = {src.data, SIZE_MAX};
    }
    if (bytes < width) {
        Vector temp;
        entry(sources.data(), temp.data(), 0);
        std::memcpy(output, temp.data(), bytes);
    } else
        entry(sources.data(), output, bytes - width);
    return Status::complete;
}
} // namespace hap::device

#include "device/execute.hpp"
#include "common/device/select.hpp"

namespace hap::device {
Status execute(const Image& image, Inputs inputs, void* dst, size_t count, Dispatch& sample) noexcept {
    if (image.target == Target::cpu || !allowed(preference(), image.target))
        return Status::unavailable;
    if (image.magic != format || static_cast<size_t>(image.lane) >= lane_count ||
        inputs.size() != image.arity || inputs.empty() || inputs.size() > max_inputs || image.bytes < 64 ||
        image.bytes > 65536 || !dst || !count || count > SIZE_MAX / 4)
        return Status::rejected;
    for (auto input : inputs)
        if (!input.data || (inputs.size() == 1 && input.broadcast))
            return Status::rejected;
    try {
        sample.entered = Dispatch::Clock::now();
        Status status;
        switch (image.target) {
#ifdef _WIN32
        case Target::sm75:
            status = submit_nvidia(image, inputs, dst, count, sample);
            break;
        case Target::xe_lp:
            status = submit_intel(image, inputs, dst, count, sample);
            break;
#endif
        default:
            return Status::rejected;
        }
        if (status == Status::complete)
            sample.finish();
        return status;
    } catch (...) {
        // No observable application operation has occurred on the device.
        return Status::lost;
    }
}
} // namespace hap::device

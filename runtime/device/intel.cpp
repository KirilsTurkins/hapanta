#include "device/execute.hpp"
#include "common/device/intel.hpp"

#include <algorithm>
#include <array>
#include <mutex>

namespace hap::device {
namespace {
using intel::Handle;
// Level Zero 1.0 descriptors. No compiler interface is linked or used.
struct Context {
    uint32_t type = 0xd;
    const void* next{};
    uint32_t flags{};
};
struct Queue {
    uint32_t type = 0xe;
    const void* next{};
    uint32_t ordinal{}, index{}, flags{}, mode = 1, priority{}; // synchronous
};
struct Allocation {
    uint32_t type = 0x15;
    const void* next{};
    uint32_t flags{}, ordinal{};
};
struct Module {
    uint32_t type = 0x1b;
    const void* next{};
    uint32_t format = 1; // ZE_MODULE_FORMAT_NATIVE
    size_t size{};
    const void* bytes{};
    const char* options{};
    const void* constants{};
};
struct Kernel {
    uint32_t type = 0x1d;
    const void* next{};
    uint32_t flags{};
    const char* name = "hap_map";
};
struct KernelProperties {
    uint32_t type = 0x1e;
    void* next{};
    uint32_t arguments{}, x{}, y{}, z{}, subgroups{}, subgroup_size{}, max_width{}, max_subgroups{};
    uint32_t local{}, private_bytes{}, spills{};
    uint8_t uuid[32]{};
};
static_assert(offsetof(KernelProperties, uuid) == 60 && sizeof(KernelProperties) == 96);
struct Groups {
    uint32_t x, y = 1, z = 1;
};

struct Api {
    const intel::Driver& loader;
    using D = DriverLibrary;
    D::Entry<Handle, const Context*, Handle*> create =
        loader.entry<Handle, const Context*, Handle*>("zeContextCreate");
    D::Entry<Handle> destroy = loader.entry<Handle>("zeContextDestroy");
    D::Entry<Handle, Handle, const Queue*, Handle*> immediate =
        loader.entry<Handle, Handle, const Queue*, Handle*>("zeCommandListCreateImmediate");
    D::Entry<Handle> close = loader.entry<Handle>("zeCommandListDestroy");
    D::Entry<Handle, const Allocation*, size_t, size_t, Handle, Handle*> allocate =
        loader.entry<Handle, const Allocation*, size_t, size_t, Handle, Handle*>("zeMemAllocDevice");
    D::Entry<Handle, Handle> release = loader.entry<Handle, Handle>("zeMemFree");
    D::Entry<Handle, Handle, const Module*, Handle*, Handle*> load =
        loader.entry<Handle, Handle, const Module*, Handle*, Handle*>("zeModuleCreate");
    D::Entry<Handle> unload = loader.entry<Handle>("zeModuleDestroy");
    D::Entry<Handle, const Kernel*, Handle*> kernel =
        loader.entry<Handle, const Kernel*, Handle*>("zeKernelCreate");
    D::Entry<Handle, KernelProperties*> properties =
        loader.entry<Handle, KernelProperties*>("zeKernelGetProperties");
    D::Entry<Handle> drop = loader.entry<Handle>("zeKernelDestroy");
    D::Entry<Handle, uint32_t, uint32_t, uint32_t> size =
        loader.entry<Handle, uint32_t, uint32_t, uint32_t>("zeKernelSetGroupSize");
    D::Entry<Handle, uint32_t, size_t, const void*> argument =
        loader.entry<Handle, uint32_t, size_t, const void*>("zeKernelSetArgumentValue");
    D::Entry<Handle, void*, const void*, size_t, Handle, uint32_t, Handle*> copy =
        loader.entry<Handle, void*, const void*, size_t, Handle, uint32_t, Handle*>(
            "zeCommandListAppendMemoryCopy");
    D::Entry<Handle, void*, const void*, size_t, size_t, Handle, uint32_t, Handle*> fill =
        loader.entry<Handle, void*, const void*, size_t, size_t, Handle, uint32_t, Handle*>(
            "zeCommandListAppendMemoryFill");
    D::Entry<Handle, Handle, const Groups*, Handle, uint32_t, Handle*> launch =
        loader.entry<Handle, Handle, const Groups*, Handle, uint32_t, Handle*>(
            "zeCommandListAppendLaunchKernel");
    bool ready() const {
        return create && destroy && immediate && close && allocate && release && load && unload && kernel &&
               properties && drop && size && argument && copy && fill && launch;
    }
};
struct Entry {
    const Image* image{};
    Handle module{}, kernel{};
};

class Session {
    const Api api{intel::driver()};
    std::mutex lock;
    Handle device{}, context{}, list{};
    std::array<Handle, max_inputs + 1> buffers{}; // Input zero, output, then remaining inputs.
    std::array<Entry, module_slots> modules{};
    size_t victim{};
    bool failed{};

    bool open() {
        auto choice = api.loader.select();
        Context desc{};
        if (!choice.device || !api.ready() || api.create(choice.driver, &desc, &context))
            return false;
        device = choice.device;
        Queue q{};
        q.ordinal = choice.queue;
        return !api.immediate(context, device, &q, &list);
    }
    void discard(Entry& slot) {
        if (slot.kernel)
            api.drop(slot.kernel);
        if (slot.module)
            api.unload(slot.module);
        slot = {};
    }
    Handle bind(const Image& image) {
        for (auto& m : modules)
            if (m.image == &image)
                return m.kernel;
        const auto slot = victim++ % modules.size();
        auto& m = modules[slot];
        discard(m);
        Module code{};
        code.size = image.bytes;
        code.bytes = &image + 1;
        Kernel spec{};
        KernelProperties p{};
        if (api.load(context, device, &code, &m.module, nullptr) || api.kernel(m.module, &spec, &m.kernel) ||
            api.properties(m.kernel, &p) || p.arguments != image.arity + 1 || p.x != intel_width ||
            p.y != 1 || p.z != 1 || p.max_width < intel_width || p.local || p.spills ||
            api.size(m.kernel, intel_width, 1, 1)) {
            discard(m);
            return nullptr;
        }
        for (uint32_t i = 0; i <= image.arity; ++i) {
            if (api.argument(m.kernel, i, sizeof(Handle), &buffers[i])) {
                discard(m);
                return nullptr;
            }
        }
        m.image = &image;
        resident(image, slot);
        return m.kernel;
    }
    void reset() {
        for (auto& m : modules)
            discard(m);
        if (list)
            api.close(list);
        list = nullptr;
        for (auto& buf : buffers) {
            if (buf)
                api.release(context, buf);
            buf = nullptr;
        }
        if (context)
            api.destroy(context);
        context = nullptr;
        failed = true;
    }
    Status run(const Image& image, Inputs inputs, uint8_t* output, size_t count, Dispatch& sample) {
        Allocation spec{};
        for (uint32_t i = 0; i <= image.arity; ++i)
            if (!buffers[i] && api.allocate(context, &spec, staging_bytes, 64, device, &buffers[i]))
                return Status::lost;
        auto kernel = bind(image);
        if (!kernel)
            return Status::rejected;
        const size_t width = image.lane == Lane::byte ? 1 : 4;
        sample.submitted = Dispatch::Clock::now();
        size_t offset = 0;
        while (count) {
            const size_t n = std::min(count, staging_bytes / width);
            const Groups grid{static_cast<uint32_t>((n + intel_width - 1) / intel_width)};
            const auto bytes = n * width;
            const auto padded = grid.x * intel_width * width;
            // Each eight-lane group has a private, fully initialized
            // span. Padding exists only in device staging. No host read
            // or result copy ever extends past the logical tail.
            auto transfer = [&](void* dest, Input src) {
                if (src.broadcast)
                    return api.fill(list, dest, src.data, width, padded, nullptr, 0, nullptr) == 0;
                const uint8_t zero{};
                if (bytes != padded && api.fill(list, static_cast<uint8_t*>(dest) + bytes, &zero, 1,
                                                padded - bytes, nullptr, 0, nullptr))
                    return false;
                return !api.copy(list, dest, static_cast<const uint8_t*>(src.data) + offset, bytes, nullptr,
                                 0, nullptr);
            };
            for (uint32_t i = 0; i < image.arity; ++i)
                if (!transfer(buffers[i ? i + 1 : 0], inputs[i]))
                    return Status::lost;
            if (api.launch(list, kernel, &grid, nullptr, 0, nullptr) ||
                api.copy(list, output + offset, buffers[1], bytes, nullptr, 0, nullptr))
                return Status::lost;
            offset += bytes;
            count -= n;
        }
        return Status::complete;
    }

  public:
    ~Session() {
        reset();
    }
    Status apply(const Image& image, Inputs inputs, void* output, size_t count, Dispatch& sample) {
        sample.queued = Dispatch::Clock::now();
        std::lock_guard guard(lock);
        sample.acquired = Dispatch::Clock::now();
        if (failed)
            return Status::unavailable;
        if (!context && !open()) {
            reset();
            return Status::unavailable;
        }
        auto status = run(image, inputs, static_cast<uint8_t*>(output), count, sample);
        if (status == Status::lost)
            reset();
        return status;
    }
};
} // namespace

Status submit_intel(const Image& image, Inputs inputs, void* dst, size_t count, Dispatch& sample) {
    static Session session;
    const auto status = session.apply(image, inputs, dst, count, sample);
    if (status == Status::unavailable || status == Status::lost)
        unavailable(image.target);
    return status;
}
} // namespace hap::device

#include "device/execute.hpp"

#include "common/device/nvidia.hpp"
#include "common/device/turing.hpp"

#include <algorithm>
#include <array>
#include <mutex>

namespace hap::device {
namespace {
using Context = void*;
using Module = void*;
using Function = void*;
using Address = uint64_t;
struct Api {
    const nvidia::Driver& library;
    using D = nvidia::Driver;
    D::Entry<Context*, unsigned, int> create = library.entry<Context*, unsigned, int>("cuCtxCreate_v2");
    D::Entry<Context> destroy = library.entry<Context>("cuCtxDestroy_v2");
    D::Entry<Context> push = library.entry<Context>("cuCtxPushCurrent_v2");
    D::Entry<Context*> pop = library.entry<Context*>("cuCtxPopCurrent_v2");
    D::Entry<Module*, const void*> load = library.entry<Module*, const void*>("cuModuleLoadData");
    D::Entry<Module> unload = library.entry<Module>("cuModuleUnload");
    D::Entry<Function*, Module, const char*> function =
        library.entry<Function*, Module, const char*>("cuModuleGetFunction");
    D::Entry<int*, int, Function> attribute = library.entry<int*, int, Function>("cuFuncGetAttribute");
    D::Entry<Function, size_t, size_t*, size_t*> parameter =
        library.entry<Function, size_t, size_t*, size_t*>("cuFuncGetParamInfo");
    D::Entry<Address*, size_t> allocate = library.entry<Address*, size_t>("cuMemAlloc_v2");
    D::Entry<Address> release = library.entry<Address>("cuMemFree_v2");
    D::Entry<Address, const void*, size_t> send =
        library.entry<Address, const void*, size_t>("cuMemcpyHtoD_v2");
    D::Entry<void*, Address, size_t> receive = library.entry<void*, Address, size_t>("cuMemcpyDtoH_v2");
    using Launch = D::Entry<Function, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned,
                            void*, void**, void**>;
    Launch launch = library.entry<Function, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned,
                                  unsigned, void*, void**, void**>("cuLaunchKernel");
    D::Entry<> synchronize = library.entry<>("cuCtxSynchronize");
    bool ready() const {
        return create && destroy && push && pop && load && unload && function && attribute && parameter &&
               allocate && release && send && receive && launch && synchronize;
    }
};
struct Entry {
    const Image* image{};
    Module module{};
    Function kernel{};
};

// One private context per process. Never reset a primary context belonging
// to the application or its renderer. Bound the scratch space independently
// of the size of the array, and never cache a host pointer.
class Session {
    const Api api{nvidia::driver()};
    std::mutex lock;
    Context context{};
    static constexpr size_t capacity = staging_bytes;
    // The logical arity excludes the output, which owns slot one.
    std::array<Address, turing::max_sources + 1> buffers{};
    std::array<Entry, module_slots> modules{};
    size_t victim{};
    bool failed{};

    Status acquire() {
        if (failed || !api.ready())
            return Status::unavailable;
        if (context)
            return api.push(context) ? Status::lost : Status::complete;
        const int device = api.library.select();
        if (device < 0 || api.create(&context, 0, device)) {
            failed = true;
            return Status::unavailable;
        }
        // cuCtxCreate pushes this context onto the calling thread.
        return Status::complete;
    }
    // Check what the driver actually loaded, independently of the ELF writer.
    // The following CUDA function attributes are max threads per block,
    // registers per thread, and the target SM revision.
    bool compatible(Function kernel, turing::Layout layout) const {
        constexpr int max_threads = 0, num_regs = 4, binary_version = 6;
        int threads{}, registers{}, sm{};
        if (!kernel || api.attribute(&threads, max_threads, kernel) || threads < int(block) ||
            api.attribute(&registers, num_regs, kernel) || registers < 0 ||
            !layout.accepts(static_cast<uint32_t>(registers)) || api.attribute(&sm, binary_version, kernel) ||
            sm != int(Target::sm75))
            return false;
        for (uint32_t i = 0; i < layout.arguments(); ++i) {
            size_t offset{}, size{};
            if (api.parameter(kernel, i, &offset, &size) || layout.offset(i) != offset ||
                layout.bytes(i) != size)
                return false;
        }
        return true;
    }
    Function bind(const Image& image) {
        for (auto& m : modules)
            if (m.image == &image)
                return m.kernel;
        const auto slot = victim++ % modules.size();
        auto& m = modules[slot];
        if (m.module && api.unload(m.module))
            return nullptr;
        m = {};
        Module handle{};
        if (api.load(&handle, &image + 1))
            return nullptr;
        Function kernel{};
        if (api.function(&kernel, handle, "hap_map") || !compatible(kernel, {image.arity})) {
            api.unload(handle);
            return nullptr;
        }
        m = {&image, handle, kernel};
        resident(image, slot);
        return kernel;
    }
    Status run(const Image& image, Inputs inputs, uint8_t* dst, size_t count, Dispatch& sample) {
        const auto kernel = bind(image);
        if (!kernel)
            return Status::rejected;
        const uint32_t width = image.lane == Lane::byte ? 1 : 4;
        std::array<uint32_t, turing::max_sources> strides{};
        std::array<void*, 2 * turing::max_sources + 2> args{};
        const auto count_slot = image.arity + 1;
        uint32_t n{};
        for (uint32_t slot = 0; slot < count_slot; ++slot) {
            if (!buffers[slot] && api.allocate(&buffers[slot], capacity))
                return Status::lost;
            args[slot] = &buffers[slot];
        }
        args[count_slot] = &n;
        for (uint32_t i = 0; i < image.arity; ++i) {
            strides[i] = inputs[i].broadcast ? 0u : width;
            if (image.arity > 1)
                args[count_slot + 1 + i] = &strides[i];
        }
        sample.submitted = Dispatch::Clock::now();
        size_t offset = 0;
        while (count) {
            n = static_cast<uint32_t>(std::min(count, capacity / width));
            const auto bytes = n * width;
            for (uint32_t i = 0; i < image.arity; ++i) {
                const auto input = inputs[i];
                if (offset && input.broadcast)
                    continue;
                if (api.send(buffers[i ? i + 1 : 0], static_cast<const uint8_t*>(input.data) + offset,
                             input.broadcast ? width : bytes))
                    return Status::lost;
            }
            if (api.launch(kernel, (n + block - 1) / block, 1, 1, block, 1, 1, 0, nullptr, args.data(),
                           nullptr) ||
                api.synchronize() || api.receive(dst, buffers[1], bytes))
                return Status::lost;
            offset += bytes;
            dst += bytes;
            count -= n;
        }
        return Status::complete;
    }
    void discard() {
        // Destroying our private context releases any unfinished work,
        // scratch allocations and modules after a failed submission.
        if (context)
            api.destroy(context);
        context = nullptr;
        failed = true;
    }

  public:
    ~Session() {
        if (context && !api.push(context)) {
            for (auto& m : modules)
                if (m.module)
                    api.unload(m.module);
            for (auto buffer : buffers)
                if (buffer)
                    api.release(buffer);
            Context previous{};
            api.pop(&previous);
        }
        discard();
    }
    Status apply(const Image& image, Inputs inputs, void* dst, size_t count, Dispatch& sample) {
        sample.queued = Dispatch::Clock::now();
        std::lock_guard guard(lock);
        sample.acquired = Dispatch::Clock::now();
        auto status = acquire();
        if (status == Status::complete) {
            status = run(image, inputs, static_cast<uint8_t*>(dst), count, sample);
            Context detached{};
            if (api.pop(&detached) || detached != context)
                status = Status::lost;
        }
        if (status == Status::lost)
            discard();
        return status;
    }
};
} // namespace

Status submit_nvidia(const Image& image, Inputs inputs, void* dst, size_t count, Dispatch& sample) {
    if (!image.arity || image.arity > turing::max_sources || image.arity != inputs.size())
        return Status::rejected;
    static Session session;
    const auto status = session.apply(image, inputs, dst, count, sample);
    if (status == Status::unavailable || status == Status::lost)
        unavailable(image.target);
    return status;
}
} // namespace hap::device

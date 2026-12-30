#include "core/work.hpp"
#include <hapanta/detail/probe.hpp>
#include <hapanta/detail/fp.hpp>

#include <array>
#include <atomic>
#ifndef _WIN32
#include <cstdlib>
#include <semaphore>
#include <thread>
#endif

namespace hap::work {
namespace {
const host::Topology& topology() noexcept {
    static const auto info = [] {
        try {
            return host::topology(host::allowed());
        } catch (...) {
            return host::Topology{};
        }
    }();
    return info;
}

unsigned limit() noexcept {
    const auto cores = std::clamp(topology().cores, 1u, maximum);
    // HAPANTA_WORKERS can only reduce the limit, including to one.
#ifdef _WIN32
    wchar_t value[12]{};
    const auto size = GetEnvironmentVariableW(L"HAPANTA_WORKERS", value, 12);
#else
    const auto* value = std::getenv("HAPANTA_WORKERS");
    const auto size = value ? std::char_traits<char>::length(value) : 0;
#endif
    if (!size)
        return cores;
    if (size >= 12)
        return 1;
    unsigned n = 0;
    for (size_t i = 0; i < size; ++i) {
        if (value[i] < L'0' || value[i] > L'9')
            return 1;
        n = std::min(maximum, n * 10u + unsigned(value[i] - L'0'));
    }
    return std::clamp(n, 1u, cores);
}

struct Batch {
    size_t n, multiple, units;
    unsigned tasks;
    Body fn;
    const void* context;
    std::array<uint64_t, maximum> errors{};
    std::atomic<unsigned> next{1};

    size_t boundary(unsigned i) const {
        if (i == tasks)
            return n;
        return (i * (units / tasks) + std::min<size_t>(i, units % tasks)) * multiple;
    }
    void run(unsigned i) {
        const auto first = boundary(i);
        const auto size = boundary(i + 1) - first;
        errors[i] = fn(context, first, size);
    }
    void claim() noexcept {
        unsigned i = next.fetch_add(1, std::memory_order_relaxed);
        const auto previous = native::detail::fp_control();
        native::detail::set_fp_control(native::detail::default_fp_control);
        run(i);
        native::detail::set_fp_control(previous);
    }
#ifdef _WIN32
    static void CALLBACK invoke(PTP_CALLBACK_INSTANCE, void* context, PTP_WORK) noexcept {
        static_cast<Batch*>(context)->claim();
    }
#endif
};
#ifndef _WIN32
// Reuse a calling thread's workers across independent kernels. Each
// worker owns one outstanding partition and never shares an arena.
class Worker {
    std::binary_semaphore ready{0}, finished{0};
    std::thread thread;
    Batch* pending{};

  public:
    void post(Batch& batch) {
        if (!thread.joinable())
            thread = std::thread([this] {
                for (;;) {
                    ready.acquire();
                    if (!pending)
                        return;
                    pending->claim();
                    finished.release();
                }
            });
        pending = &batch;
        ready.release();
    }
    void join() {
        finished.acquire();
    }
    ~Worker() {
        if (thread.joinable()) {
            pending = nullptr;
            ready.release();
            thread.join();
        }
    }
};
#endif
} // namespace
size_t l2_bytes() noexcept {
    return topology().l2;
}
unsigned capacity() noexcept {
    static const unsigned value = limit();
    return value;
}
uint64_t dispatch(size_t n, size_t grain, size_t multiple, Body fn, const void* context) noexcept {
    // Limit both thread count and the amount of partial work. Only the
    // last interval can contain a fraction of a tile.
    const auto units = n / multiple + size_t(n % multiple != 0);
    const auto count = static_cast<unsigned>(std::min<size_t>({units, n / grain, capacity()}));
    if (count < 2)
        return fn(context, 0, n);
    Batch batch{n, multiple, units, count, fn, context};
#ifdef _WIN32
    auto work = CreateThreadpoolWork(Batch::invoke, &batch, nullptr);
    if (!work)
        return fn(context, 0, n);
    for (unsigned i = 1; i < count; ++i)
        SubmitThreadpoolWork(work);
    batch.run(0);
    WaitForThreadpoolWorkCallbacks(work, FALSE);
    CloseThreadpoolWork(work);
#else
    static thread_local std::array<Worker, maximum - 1> workers;
    unsigned submitted = 0;
    try {
        for (; submitted + 1 < count; ++submitted)
            workers[submitted].post(batch);
    } catch (const std::system_error&) {
        // Resource pressure can prevent new threads. Already posted
        // partitions must finish exactly once, even on this path.
        for (unsigned i = submitted + 1; i < count; ++i)
            batch.claim();
    }
    batch.run(0);
    for (unsigned i = 0; i < submitted; ++i)
        workers[i].join();
#endif
    // Source order is determined by the logical chunk, never by the
    // order in which the independent callbacks happened to complete.
    for (auto error : batch.errors)
        if (error)
            return error;
    return 0;
}
} // namespace hap::work

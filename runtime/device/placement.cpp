#include "device/placement.hpp"
#include "device/execute.hpp"
#include "common/device/select.hpp"

#include <array>
#include <atomic>
#include <bit>
#include <cstdio>

namespace hap::device {
namespace {
struct Slot {
    const Image* image{};
    size_t group{};
    unsigned vectors{};
    HostLoop path{};
    History history{};
};

// Limit memory, isolate callers and avoid locks on CPU-only hot paths.
// The tag is checked after indexing, so a collision only drops a sample.
History& history(const Image& image, Batch batch) noexcept {
    static thread_local std::array<Slot, 64> slots{};
    // A one-element tail after a full chunk needs another launch.
    // Avoid mixing that observation with a single transfer.
    const auto group = static_cast<size_t>(std::bit_width(batch.count - 1));
    auto hash = (reinterpret_cast<uintptr_t>(&image) >> 3) ^ (group * 37 + batch.vectors * 13);
    auto& slot = slots[(hash ^ (hash >> 9)) % slots.size()];
    if (slot.image != &image || slot.group != group || slot.vectors != batch.vectors ||
        slot.path != batch.host)
        slot = {&image, group, batch.vectors, batch.host, {}};
    return slot.history;
}

// A command sample is local to the same adapter, directions and order
// of magnitude of bytes per input. The estimator knows the graph's cost
// independently. Never cross a one-shot transfer with a chunked stream.
Traffic& traffic(const Image& image, Batch batch) noexcept {
    struct Entry {
        Target target{};
        uint32_t arity{}, vectors{};
        size_t group{};
        bool chunked{};
        Traffic samples{};
    };
    static thread_local std::array<Entry, 32> slots{};
    const size_t width = image.lane == Lane::byte ? 1 : 4;
    const size_t capacity = staging_bytes / width;
    const auto group = static_cast<size_t>(std::bit_width(std::min(batch.count, capacity) * width));
    const bool chunked = batch.count > capacity;
    auto& e = slots[(group * 13 + image.arity * 7 + batch.vectors * 3 + chunked) % slots.size()];
    if (e.target != image.target || e.arity != image.arity || e.vectors != batch.vectors ||
        e.group != group || e.chunked != chunked)
        e = {image.target, image.arity, batch.vectors, group, chunked, {}};
    return e.samples;
}

// Session state is shared by all calling threads. Only an adapter can
// announce a loaded module. No driver gets opened to inspect this state.
struct Activity {
    Backlog backlog;
    std::atomic<State> state{State::cold};
    std::array<std::atomic<const Image*>, module_slots> loaded{};
};
Activity& current(Target target) noexcept {
    static Activity nvidia, intel;
    return target == Target::sm75 ? nvidia : intel;
}
State activity(const Image& image) noexcept {
    auto& a = current(image.target);
    auto state = a.state.load(std::memory_order_relaxed);
    if (state == State::open)
        for (auto& item : a.loaded)
            if (item.load(std::memory_order_relaxed) == &image)
                return State::resident;
    return state;
}
const char* description(HostLoop path) {
    switch (path) {
    case HostLoop::fused:
        return "simd";
    case HostLoop::native:
        return "native";
    case HostLoop::cells:
        return "cells";
    case HostLoop::table:
        return "table";
    default:
        return "primitive";
    }
}
const char* description(Decision reason) {
    switch (reason) {
    case Decision::small:
        return "one-vector";
    case Decision::cooldown:
        return "cooldown";
    case Decision::cpu:
        return "host-cost";
    case Decision::margin:
        return "margin";
    case Decision::setup:
        return "setup";
    case Decision::queue:
        return "queue";
    case Decision::refresh:
        return "recheck-host";
    case Decision::device:
        return "device-cost";
    default:
        return "unavailable";
    }
}
const char* description(State state) {
    switch (state) {
    case State::cold:
        return "cold";
    case State::open:
        return "open";
    case State::resident:
        return "resident";
    default:
        return "unavailable";
    }
}
} // namespace

void resident(const Image& image, size_t index) noexcept {
    auto& a = current(image.target);
    a.loaded[index % a.loaded.size()].store(&image, std::memory_order_relaxed);
    a.state.store(State::open, std::memory_order_relaxed);
}

void unavailable(Target target) noexcept {
    current(target).state.store(State::unavailable, std::memory_order_relaxed);
}

bool Trial::choose(const Image& candidate, Batch frame, Reservation& reservation) noexcept {
    if (candidate.mode == Mode::probe)
        return true;
    if (candidate.target == Target::cpu || (!candidate.trace() && frame.count <= candidate.work.lanes))
        return false;
    if (!allowed(preference(), candidate.target)) {
        if (candidate.trace())
            std::fprintf(stderr, "Hapanta GPU CPU fallback lanes=%zu arity=%u visibility disabled\n",
                         frame.count, candidate.arity);
        return false;
    }
    state = activity(candidate);
    auto& observed = history(candidate, frame);
    auto& link = traffic(candidate, frame);
    price = estimate(candidate, frame, state, observed, link);
    device = reservation.claim(current(candidate.target).backlog, price);
    if (candidate.trace())
        std::fprintf(stderr,
                     "Hapanta GPU %s selected lanes=%zu arity=%u vectors=%u chunks=%zu bytes=%.0f "
                     "steps=%u host=%s state=%s cpu=%.0fns gpu=%.0fns setup=%.0fns samples=%s/%s traffic=%s "
                     "credit=%.0fns queued=%.0fns reason=%s\n",
                     device ? description(candidate.target) : "CPU", frame.count, candidate.arity,
                     frame.vectors, price.chunks, price.bytes, unsigned(candidate.work.steps),
                     description(frame.host), description(state), price.cpu, price.gpu, price.setup,
                     observed.cpu ? "cpu" : "-", observed.gpu ? "gpu" : "-",
                     link.remaining ? "observed" : "initial", price.credit, price.queued,
                     description(price.reason));
    link.advance();
    if (state != State::unavailable && (frame.count > candidate.work.lanes || candidate.trace())) {
        image = &candidate;
        batch = frame;
        start = Clock::now();
    }
    return device;
}

void Trial::finish() noexcept {
    if (!image)
        return;
    const double ns = std::max(1.0, std::chrono::duration<double, std::nano>(Clock::now() - start).count());
    auto& observed = history(*image, batch);
    observe(observed, batch, price, state, device, ns, dispatch.wait);
    if (device && state == State::resident)
        traffic(*image, batch).observe(dispatch.commands, price.commands);
    if (image->trace()) {
        if (device)
            std::fprintf(stderr, "Hapanta GPU measured wait=%.0fns setup=%.0fns commands=%.0fns\n",
                         dispatch.wait, dispatch.setup, dispatch.commands);
        if (device || batch.host == HostLoop::fused)
            std::fprintf(stderr, "Hapanta GPU %s%s lanes=%zu arity=%u status=0\n",
                         device ? description(image->target) : "CPU SIMD", device ? " executed" : "",
                         batch.count, image->arity);
        std::fprintf(stderr, "Hapanta GPU observed %s lanes=%zu total=%.0fns\n",
                     device ? description(image->target) : "CPU", batch.count, ns);
    }
    image = nullptr;
}

} // namespace hap::device

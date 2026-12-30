#pragma once

#include "common/device/image.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace hap::device {
// These classes describe the host implementation after ordinary dispatch.
enum class HostLoop : uint8_t { native, table, primitive, cells, fused };
enum class State : uint8_t { cold, open, resident, unavailable };
struct Batch {
    size_t count;
    unsigned vectors;
    HostLoop host;
};

// Independent estimates for comparable frames. Times are elapsed
// nanoseconds. Retain one prior host observation to reject isolated stalls.
inline constexpr double margin = 1.25;
inline constexpr unsigned refresh_after = 64;
struct History {
    double cpu{}, gpu{}, saved{};
    unsigned cooldown{}, warm{};
    double previous_cpu{};
};
// Normalize the copy/launch/synchronization interval against its original
// estimate. Adjacent equations with comparable traffic can use the same
// observation, without attributing host packing or initialization to I/O.
struct Traffic {
    double ratio{};
    unsigned remaining{};

    void observe(double ns, double prior) noexcept {
        if (ns <= 0 || prior <= 0)
            return;
        const double r = std::clamp(ns / prior, 0.25, 16.0);
        ratio = remaining ? 0.5 * (ratio + r) : r;
        remaining = 16;
    }
    void advance() noexcept {
        if (remaining && !--remaining)
            ratio = 0;
    }
};
enum class Decision { unavailable, small, cooldown, cpu, margin, setup, queue, refresh, device };
struct Estimate {
    size_t chunks{};
    double bytes{}, cpu{}, gpu{}, setup{}, commands{};
    double service{}, credit{}, queued{};
    Decision reason{Decision::unavailable};

    bool submit() const noexcept {
        return reason == Decision::device;
    }
    bool profitable() const noexcept {
        return cpu > margin * (setup - credit + gpu + queued);
    }
};

// Pure decision function. It never loads a driver, calls into the OS,
// touches an array, executes an equation or reads an application value.
inline Estimate estimate(const Image& image, Batch batch, State state, const History& seen,
                         const Traffic& link = {}) noexcept {
    Estimate e{};
    if (!batch.count || !batch.vectors || batch.vectors > image.arity || !image.work.lanes ||
        (image.target != Target::sm75 && image.target != Target::xe_lp) || state == State::unavailable)
        return e;
    const auto& work = image.work;
    const double n = static_cast<double>(batch.count);
    const unsigned width = image.lane == Lane::byte ? 1 : 4;
    const auto capacity = staging_bytes / width;
    e.chunks = 1 + (batch.count - 1) / capacity;
    const double chunks = static_cast<double>(e.chunks);
    const bool discrete = image.target == Target::sm75;
    const double scalars = image.arity - batch.vectors;
    // A broadcast costs one scalar copy on Turing and a device fill per
    // chunk on Xe-LP. Include the output, including the last partial chunk.
    e.bytes = width * (n * (1 + batch.vectors) + scalars * (discrete ? 1 : chunks));
    const auto memory = e.bytes / 24;
    switch (batch.host) {
    case HostLoop::fused:
    case HostLoop::native:
        e.cpu = 250 + memory + n * (0.25 + 0.6 * work.cpu / work.lanes);
        break;
    case HostLoop::table:
        e.cpu = 250 + memory + n;
        break;
    case HostLoop::primitive:
        e.cpu = 500 + memory + n * (image.lane == Lane::integer ? 24.0 : 1.5) * work.cpu;
        break;
    case HostLoop::cells:
        e.cpu = 500 + n * (750 + 250.0 * work.steps);
        break;
    }
    // Priors for a single submission, not measured hardware limits.
    // Replace both with real call times for this graph and kind of batch.
    const double ready = discrete ? 120e6 : 80e6;
    const double load = discrete ? 300e3 : 600e3;
    e.setup = state == State::cold ? ready + load : state == State::open ? load : 0;
    const double commands = discrete ? 38e3 + 18e3 * batch.vectors : 280e3 + 130e3 * image.arity;
    const double broadcasts = discrete ? 15e3 * scalars : 0;
    e.commands = chunks * commands + broadcasts + e.bytes / (discrete ? 5 : 6) + n * work.gpu * 0.02;
    e.service = e.commands * (link.remaining ? link.ratio : 1.0);
    e.gpu = e.service;
    // Narrowing, range checks and constructing an observable result are
    // part of execution time. Native transfers alone are not the total.
    double checks = 0;
    if (image.lane == Lane::integer)
        checks = n * (33 + 12 * batch.vectors);
    else if (image.lane == Lane::real)
        checks = n * (1 + batch.vectors) * 0.4;
    else if (image.lane == Lane::i32 && image.limit != (1u << 31))
        checks = n * batch.vectors;
    e.gpu += checks;
    if (batch.host == HostLoop::fused)
        e.cpu += checks;
    if (seen.cpu > 0)
        e.cpu = seen.cpu * n;
    if (seen.gpu > 0)
        e.gpu = seen.gpu * n;
    // A sustained series of eligible CPU calls can justify opening the
    // adapter. Credit can pay for setup only, never for a slower warm path.
    e.credit = std::min(e.setup, seen.saved);
    if (batch.count <= work.lanes)
        e.reason = Decision::small;
    else if (seen.cooldown)
        e.reason = Decision::cooldown;
    else if (e.cpu <= e.gpu)
        e.reason = Decision::cpu;
    else if (e.cpu <= margin * e.gpu)
        e.reason = Decision::margin;
    else if (!e.profitable())
        e.reason = Decision::setup;
    // A close win can disappear when the CPU becomes free again. Recheck
    // using one ordinary call after a long run, never an extra evaluation.
    // Avoid a deliberate return to an expensive per-cell implementation.
    else if (state == State::resident && seen.warm >= refresh_after && e.cpu <= 2 * e.gpu)
        e.reason = Decision::refresh;
    else
        e.reason = Decision::device;
    return e;
}

// Measurements are complete wall times, including host conversion,
// output checks, queueing and synchronization. A slow warm submission
// gives the host a new sample window. Never time a second evaluation.
inline void observe(History& h, Batch batch, const Estimate& price, State state, bool submitted, double ns,
                    double wait = 0) noexcept {
    if (!batch.count || ns <= 0)
        return;
    // The full latency still triggers a cooldown. Keep local mutex wait
    // out of the service rate because pending work is priced separately.
    const auto count = static_cast<double>(batch.count);
    const auto sample = std::max(1.0, ns - wait) / count;
    if (submitted) {
        if (state != State::resident)
            return;
        h.gpu = h.gpu == 0 ? sample : 0.5 * (h.gpu + sample);
        h.warm = std::min(refresh_after, h.warm + 1);
        h.previous_cpu = 0;
        if (ns * margin > price.cpu) {
            h.cooldown = 16;
            h.saved = 0;
        }
    } else {
        // One descheduled CPU call must not finance an entire context
        // opening or make the host look permanently slow. Accept a faster
        // rate immediately. Require a second slow sample to raise it.
        const auto confirmed = std::min(sample, std::max(h.previous_cpu, price.cpu / count));
        h.previous_cpu = sample;
        h.warm = 0;
        h.cpu = h.cpu && confirmed > h.cpu ? 0.5 * (h.cpu + confirmed) : confirmed;
        if (h.cooldown && !--h.cooldown)
            h.gpu = 0;
        const double cost = h.cpu * count;
        if (cost <= margin * price.gpu)
            h.saved = 0;
        else if (price.setup)
            h.saved = std::min(price.setup, h.saved + (cost - price.gpu) * 0.5);
    }
}
} // namespace hap::device

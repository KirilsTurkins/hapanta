#include "standard/data/providers.hpp"
#include "standard/system/time.hpp"
#include "core/fixed.hpp"

#include <bit>
#include <chrono>
#include <thread>

namespace hap::rt::lib {
using namespace std::chrono;

std::shared_ptr<Clock> clock_port(const V& x, bool timer) {
    auto port = handle<Clock>(x);
    if (port->life)
        port->life->check();
    require(port->timer == timer, timer ? "expected a timer" : "expected a wall clock");
    return port;
}
Integer Clock::sample() {
    // All physical readings go through the compiled clock imports.
    if (!logical)
        throw std::logic_error("expected a logical clock");
    std::lock_guard lock(guard);
    if (log)
        log->add(timer ? "measure" : "now", timer ? duration(tick) : instant(wall));
    return timer ? tick : wall;
}
void Clock::sleep(const Integer& ns) {
    require(!ns.neg(), "negative sleep interval");
    context.poll();
    if (logical) {
        std::lock_guard lock(guard);
        if (log)
            log->add("sleep", duration(ns));
        auto end = tick + ns;
        if (context.logical_end && end >= *context.logical_end) {
            tick = *context.logical_end;
            throw Cancelled{};
        }
        tick = std::move(end);
    } else {
        const auto start = Monotonic::now();
        const auto wait = nanoseconds(ns.signed64());
        const auto due =
            wait >= Monotonic::time_point::max() - start ? Monotonic::time_point::max() : start + wait;
        do {
            context.poll();
            const auto now = Monotonic::now();
            if (now >= due)
                return;
            std::this_thread::sleep_until(std::min({due, context.deadline, now + milliseconds(10)}));
        } while (true);
    }
}
V Clock::dispatch(const host::Import& api, SystemCall call, const V& arg) {
    bool ignored = false;
    return read(api, call, arg, nullptr, ignored);
}
V Clock::read(const host::Import& api, SystemCall call, const V& arg, Site destination, bool& mapped) {
    if (life)
        life->check();
    const bool wall_time = api.access == host::Access::wall;
    require(api.access != host::Access::file, "expected a clock operation");
    require(timer != wall_time, wall_time ? "expected a wall clock" : "expected a timer");
    require(!arg.form && arg.scalar() && arg.kind == Kind::unit, "clock read requires unit");
    if (logical) {
        // Fixture values can exceed the physical counter range. Never
        // narrow them or touch the machine clock in a deterministic run.
        if (api.access == host::Access::frequency)
            return tag("logical", integer(1000000000));
        return tag("logical", int_value(sample()));
    }
    uint64_t bits = 0;
    if (!physical(call, bits))
        return outcome("unavailable");
    if (destination) {
        mapped = true;
        auto value = wall_time ? natural(bits) : integer(std::bit_cast<int64_t>(bits));
        return tag(destination, std::move(value));
    }
    return tag("raw", fixed_literal(wall_time ? Kind::u64 : Kind::i64, bits));
}
HAP_STD(clock,Wait) {
    auto timer = clock_port(a, true);
    auto n = whole(b);
    int64_t delay;
    if (!timer->logical && !n.fits_signed(delay))
        return outcome("unavailable");
    timer->sleep(n);
    return outcome("slept");
}
HAP_STD(fixture,Time) {
    Fixture scope(b);
    auto clock = std::make_shared<Clock>(), timer = std::make_shared<Clock>();
    clock->life = timer->life = scope.life;
    clock->log = timer->log = scope.log;
    timer->timer = true;
    clock->logical = timer->logical = true;
    clock->wall = whole(field(b, "start"));
    auto change = scope.verb([clock](P, P x, Site at) {
        std::lock_guard lock(clock->guard);
        auto next = apply(field(*x, "adjust"), int_value(clock->wall), at);
        clock->log->add("jump", field(*x, "event"));
        clock->wall = whole(next);
        return unit();
    });
    auto tick = scope.verb([timer](P, P ns, Site) {
        timer->sleep(whole(*ns));
        return unit();
    });
    auto ports =
        record({{"clock", resource(clock)}, {"timer", resource(timer)}, {"change", change}, {"tick", tick}});
    return scope.observed(run(field(b, "run"), ports, site));
}
} // namespace hap::rt::lib

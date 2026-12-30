#pragma once

#include "common/device/image.hpp"

namespace hap::device {
// Each class describes which instruction emitters can safely lower the
// graph. A target of unused means no reachable graph needs that class.
// Never store a device ordinal, driver handle, serial or transient load.
struct Targets {
    Target standard{}, extended{};
    bool operator==(const Targets&) const = default;
    bool valid() const noexcept {
        if (standard != Target::unused && standard != Target::cpu && standard != Target::sm75 &&
            standard != Target::xe_lp)
            return false;
        if (extended != Target::unused && extended != Target::cpu && extended != Target::xe_lp)
            return false;
        // A single visibility snapshot cannot produce contradictory
        // answers for two classes querying the same Intel device.
        return standard == Target::unused || standard == Target::sm75 || extended == Target::unused ||
               standard == extended;
    }
};
static_assert(sizeof(Targets) == 8);

// Lazy by construction. Unmarked code and unneeded adapters require
// no device probe. Both compilation and desktop admission use this rule.
template <class Probe> class Selection {
    Probe probe;
    Target intel{};
    Target alternative() noexcept {
        if (intel == Target::unused)
            intel = probe.intel() ? Target::xe_lp : Target::cpu;
        return intel;
    }

  public:
    Targets selected{};
    explicit Selection(Probe p) : probe(p) {}
    Target choose(bool supports_turing) noexcept {
        if (!supports_turing)
            return selected.extended = alternative();
        if (selected.standard == Target::unused)
            selected.standard = probe.nvidia() ? Target::sm75 : alternative();
        return selected.standard;
    }
    bool matches(Targets stored) noexcept {
        if (!stored.valid())
            return false;
        if (stored.standard != Target::unused)
            choose(true);
        if (stored.extended != Target::unused)
            choose(false);
        return stored == selected;
    }
};
} // namespace hap::device

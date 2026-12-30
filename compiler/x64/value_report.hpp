#pragma once

#include "x64/generate.hpp"
#include "x64/value_plan.hpp"

namespace hap::x64::value_code {
// Report each transformation at the point where its evidence is
// available. Further passes can combine or remove individual steps.
struct ValueReport {
    const std::string& title;
    Report& report;
    size_t expansions = 0;

    void note(const char* label, size_t count) const;
    void expanded(const Steps& steps, size_t total);
    void grouped(const Steps& steps) const;
    void emitted(const Steps& steps, const Homes& homes) const;
};
} // namespace hap::x64::value_code

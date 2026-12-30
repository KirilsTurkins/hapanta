#pragma once

#include "x64/value_plan.hpp"

namespace hap::x64::value_code {
// Ordered, non-overlapping runs. Only the first item carries the run
// length. The emitter fills in one hit per item and one final miss.
struct SpellingCase {
    size_t test, decision;
    size_t count = 0;
    std::optional<size_t> hit, miss;
};
std::vector<SpellingCase> spelling_cases(const ir::Function& fn, const Steps& steps);
bool short_choices(const Step& step);
} // namespace hap::x64::value_code

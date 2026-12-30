#pragma once

#include "x64/generate.hpp"
#include "x64/value_plan.hpp"
#include <bitset>

namespace hap::x64::value_code {
class Partitions {
    unsigned width, used = 0;
    bool replace = false;
    std::bitset<128> delimiters;

  public:
    explicit Partitions(Target target)
        : width(target.scalar ? 0u : (target.avx && target.avx2 ? 32u : 16u)) {}
    unsigned group(const ir::Function& fn, Steps& steps);
    void emit(obj::Image& os, Report& report) const;
};
} // namespace hap::x64::value_code

#pragma once

#include "ir/program.hpp"
#include <vector>

namespace hap::machine {
struct Frame {
    unsigned size;
    std::vector<unsigned> slots;
    std::vector<bool> forwarded;
};
struct IntegerFlow;
size_t capture_offset(uint64_t packed);
Frame layout(const ir::Function& fn, const IntegerFlow* integers = nullptr);
} // namespace hap::machine

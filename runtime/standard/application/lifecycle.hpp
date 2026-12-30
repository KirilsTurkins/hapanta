#pragma once
#include "standard/system/time.hpp"

namespace hap::rt::lib {
bool stopping();
bool wait_stop(std::chrono::milliseconds timeout);
void ready();
std::chrono::nanoseconds interval(const V& arg, int64_t low = 1, int64_t high = 86400000000000LL);
} // namespace hap::rt::lib

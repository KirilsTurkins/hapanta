#pragma once
#include "standard/data/library.hpp"

namespace hap::rt::lib {
#define HAP_PROVIDER(m, n, s) inline constexpr Mode mode_##m##_##n = Mode::s;
#include "common/providers.def"
#undef HAP_PROVIDER
} // namespace hap::rt::lib

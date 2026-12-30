#pragma once
#include "standard/data/library.hpp"

namespace hap::rt::lib {
// Only same-name adapter entries need this table. An addition to a
// package implemented entirely in Hapanta leaves these modes unchanged.
#define HAP_ADAPTER(m, n, s) inline constexpr Mode mode_##m##_##n = Mode::s;
#include "common/adapters.def"
#undef HAP_ADAPTER
} // namespace hap::rt::lib

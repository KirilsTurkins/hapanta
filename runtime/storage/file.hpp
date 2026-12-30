#pragma once
#include "storage/catalog.hpp"

namespace hap::rt::lib::db::local::io {
inline constexpr uint64_t limit = uint64_t{1} << 62;
}
#ifdef _WIN32
#include "storage/win_file.hpp"
#else
#include "platform/posix/volume.hpp"
#endif

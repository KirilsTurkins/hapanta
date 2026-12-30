#pragma once
#include "standard/data/library.hpp"

namespace hap::rt::lib {
struct LocalEndpoint final : Opaque {
    std::string kind, name;
};
} // namespace hap::rt::lib

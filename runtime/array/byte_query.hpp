#pragma once

#include "common/byte_query.hpp"
#include "core/slice.hpp"
#include "core/math.hpp"

namespace hap::rt {
using CompareBytes = uint64_t (HAPANTA_CALL *)(const uint8_t*, const uint8_t*, uint8_t*, size_t);

inline V compare_bytes(BytePredicate test, bool left, P threshold, P data, Site site) {
    return at(site, [&] {
        constexpr Math normal[]{Math::equal, Math::ne, Math::lt, Math::le, Math::gt, Math::ge};
        constexpr Math reversed[]{Math::equal, Math::ne, Math::gt, Math::ge, Math::lt, Math::le};
        const auto operation = (left ? reversed : normal)[unsigned(test)];
        V a = materialize(left ? *threshold : *data);
        V b = materialize(left ? *data : *threshold);
        return math(operation, &a, b, site);
    });
}
} // namespace hap::rt

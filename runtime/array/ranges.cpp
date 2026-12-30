#include "core/value.hpp"
#include "common/polynomial.hpp"

#include <cstring>

namespace hap::rt {
namespace {
V range_sum(const Cubic& c, const V& length) {
    if (length.form)
        return form(Kind::integer);
    // Keep the length checks and diagnostic of the original ⍳. All
    // products and both exact divisions use arbitrary precision.
    const Integer n = Integer::natural(count(length));
    Integer total = n * c[0];
    if (c[1] || c[2] || c[3]) {
        auto consecutive = n * (n - 1);
        auto triangle = divide(consecutive, 2).first;
        if (c[1])
            total = total + triangle * c[1];
        if (c[2])
            total = total + divide(consecutive * (n + n - 1), 6).first * c[2];
        if (c[3])
            total = total + triangle * triangle * c[3];
    }
    return stored(Kind::integer, Numbers{Exact(std::move(total))});
}
} // namespace
HAP_ENTRY P hp_range_sum(const char* data, P length, P, Site site) {
    return result(site, [&] {
        Cubic c;
        std::memcpy(c.data(), data, sizeof(c));
        return range_sum(c, *length);
    });
}
} // namespace hap::rt

#include "core/algorithm.hpp"
#include "core/loops.hpp"

#include <algorithm>
#include <bit>
#include <utility>

namespace hap::rt {
namespace {
// Compose the exact map x -> a*x+b according to the bits of the count.
// Doubling a prefix squares the scale and multiplies the offset by
// (1+scale). A set low bit appends one more original step.
V affine(size_t steps, const V& x, int64_t a, int64_t b) {
    if (!steps || x.form || !x.size() || (a == 1 && !b) || (a == -1 && !(steps & 1)))
        return x;
    const auto& input = x.get<Numbers>();
    if ((a < -1 || a > 1) && !(b % (1 - a))) {
        // With a large count a constant orbit may be tiny even though
        // the composed scale alone would need billions of digits.
        const Integer fixed(b / (1 - a));
        if (std::all_of(input.begin(), input.end(), [&](const auto& v) { return v.n == fixed; }))
            return x;
    }
    const Integer scale(a), bias(b);
    Integer p = scale, q = bias;
    if (a < -1 || a > 1) {
        for (auto bit = std::bit_floor(steps) >> 1; bit; bit >>= 1) {
            if (!q.zero())
                q = p * q + q;
            p = p * p;
            if (steps & bit) {
                q = scale * q + bias;
                p = scale * p;
            }
        }
    }
    Numbers values;
    values.reserve(input.size());
    if (!a)
        values.assign(input.size(), Exact(b));
    else
        for (const auto& value : input)
            values.emplace_back(p * value.n + q);
    return stored(Kind::integer, std::move(values), x.shape);
}

V translate(size_t steps, const V& x, int64_t delta, Checked add, Site origin) {
    if (!steps || !delta || x.form || !x.size())
        return x;
    const auto& input = x.get<Ints>();
    const auto magnitude = static_cast<uint64_t>(delta < 0 ? -delta : delta);
    // No signed cell can travel more than UINT32_MAX. Keep both the
    // distance calculation and the count product in range.
    const bool possible = steps <= UINT32_MAX / magnitude;
    const int64_t change = possible ? static_cast<int64_t>(steps) * delta : 0;
    Ints values;
    if (possible) {
        values.resize(input.size());
        if (std::in_range<int32_t>(change)) {
            const auto offset = static_cast<int32_t>(change);
            if (!loops::checked(add, &offset, input.data(), values.data(), input.size(), true))
                return stored(Kind::i32, std::move(values), x.shape);
        }
    }
    // A lane failing at step 2 outranks an earlier lane failing at 3.
    // Use the original input to recover that ordering, even after a
    // vector check. A wide offset can also yield legal signed results.
    size_t before = steps, first = unknown;
    for (size_t i = 0; i < input.size(); ++i) {
        const int64_t v = input[i];
        if (possible && std::in_range<int32_t>(v + change)) {
            values[i] = static_cast<int32_t>(v + change);
            continue;
        }
        const auto room = static_cast<uint64_t>(delta > 0 ? INT32_MAX - v : v - INT32_MIN);
        const auto safe = room / magnitude;
        if (safe < before) {
            before = safe;
            first = i;
            if (!safe)
                break;
        }
    }
    if (first != unknown)
        fault(origin, "i32 overflow", first);
    return stored(Kind::i32, std::move(values), x.shape);
}
} // namespace

HAP_ENTRY P hp_advance_delta(P amount, int64_t delta, P, Site site) {
    return result(site, [&] {
        auto value = Integer::natural(count(*amount)) * Integer(delta);
        return stored(Kind::integer, Numbers{Exact(std::move(value))});
    });
}
HAP_ENTRY P hp_advance_integer(P amount, P input, int64_t a, Site site, int64_t b) {
    return result(site, [&] { return affine(count(*amount), *input, a, b); });
}
HAP_ENTRY P hp_advance_i32(P amount, P input, Checked add, Site site, int64_t delta, Site origin) {
    return result(site, [&] { return translate(count(*amount), *input, delta, add, origin); });
}
} // namespace hap::rt

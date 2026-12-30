#include "gpu/program.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>

namespace hap::gpu {
namespace {
struct Range {
    int64_t low, high;
};

bool bounds(Lane lane, Step s, Range x, Range y, Range& out) {
    if (s.op > Op::freverse_subtract || (s.op >= Op::fadd) != (lane == Lane::real))
        return false;
    if (lane == Lane::real)
        return s.other != constant || std::isfinite(std::bit_cast<float>(s.immediate));
    const bool sign = signed_lane(lane);
    const int64_t low = sign ? INT32_MIN : 0;
    const int64_t high = sign ? int64_t{INT32_MAX} : lane == Lane::byte ? UINT8_MAX : UINT32_MAX;
    if (y.low < low || y.high > high)
        return false;
    out = {low, high};
    switch (s.op) {
    case Op::bit_and:
        if (x.low >= 0)
            out = {0, x.high};
        if (y.low >= 0)
            out = {0, std::min(out.high, y.high)};
        return lane != Lane::integer;
    case Op::bit_or:
        if (x.low >= 0 && y.low >= 0)
            out.low = std::max(x.low, y.low);
        return lane != Lane::integer;
    case Op::bit_xor:
        return lane != Lane::integer;
    case Op::permute:
        // Four independent selectors, restricted to bytes 0..3.
        return lane == Lane::rgba && s.other == constant && !(s.immediate & 0xffffccccu);
    case Op::add:
        out = {x.low + y.low, x.high + y.high};
        break;
    case Op::reverse_subtract:
        out = {y.low - x.high, y.high - x.low};
        break;
    case Op::multiply: {
        // All signed inputs fit i32. Check the unsigned upper bound
        // before taking products so interval arithmetic never overflows.
        if (!sign && x.high && y.high > high / x.high)
            return false;
        const auto [a, b] = std::minmax({x.low * y.low, x.low * y.high, x.high * y.low, x.high * y.high});
        out = {a, b};
        break;
    }
    case Op::minimum:
        out = {std::min(x.low, y.low), std::min(x.high, y.high)};
        break;
    case Op::maximum:
        out = {std::max(x.low, y.low), std::max(x.high, y.high)};
        break;
    case Op::absolute:
        if (!sign || s.other != constant || s.immediate)
            return false;
        out = {0, std::max(-x.low, x.high)};
        break;
    default:
        return false;
    }
    return lane != Lane::rgba && out.low >= low && out.high <= high;
}

// Prove each definition, even when a later mask would hide an overflow.
bool safe(const Map& map, uint32_t limit) {
    const bool sign = signed_lane(map.lane);
    std::array<Range, first_result + max_steps> range{};
    const int64_t magnitude = limit;
    const Range input =
        sign ? Range{-magnitude, std::min<int64_t>(INT32_MAX, magnitude)} : Range{0, magnitude};
    std::fill_n(range.begin(), map.arity, input);
    size_t i = first_result;
    for (auto s : map.steps) {
        const int64_t literal = sign ? int64_t{std::bit_cast<int32_t>(s.immediate)} : int64_t{s.immediate};
        const auto other = s.other == constant ? Range{literal, literal} : range[s.other];
        if (!bounds(map.lane, s, range[s.source], other, range[i]))
            return false;
        ++i;
    }
    return true;
}

bool connected(const Map& map) {
    if (static_cast<size_t>(map.lane) >= device::lane_count || map.steps.empty() ||
        map.steps.size() > max_steps || map.arity < 1 || map.arity > device::max_inputs ||
        (map.lane == Lane::rgba && map.arity > 2))
        return false;
    std::array<bool, first_result + max_steps> used{};
    size_t i = first_result;
    for (const auto& step : map.steps) {
        if (step.source >= i)
            return false;
        used[step.source] = true;
        if (step.other != constant) {
            if (step.other >= i || step.immediate)
                return false;
            used[step.other] = true;
        }
        ++i;
    }
    for (size_t j = 0; j < first_result; ++j)
        if (used[j] != (j < map.arity))
            return false;
    for (size_t j = first_result; j + 1 < i; ++j)
        if (!used[j])
            return false;
    return true;
}
} // namespace

std::optional<uint32_t> input_limit(const Map& map) noexcept {
    if (!connected(map))
        return {};
    // Unsigned fixed-width maps still require a proof for the whole
    // storage range. They need no extra scan at dispatch.
    if (!signed_lane(map.lane)) {
        const uint32_t limit = map.lane == Lane::byte ? UINT8_MAX : UINT32_MAX;
        if (safe(map, limit))
            return limit;
        return {};
    }
    // Both operands must satisfy the same bound. The intervals are
    // nested, so search the domain once at compilation, never per call.
    uint32_t high = 1u << 31;
    if (safe(map, high))
        return high;
    if (!safe(map, 1))
        return {};
    uint32_t low = 1;
    while (high - low > 1) {
        const auto mid = low + (high - low) / 2;
        if (safe(map, mid))
            low = mid;
        else
            high = mid;
    }
    return low;
}
bool valid(const Map& map) noexcept {
    return input_limit(map).has_value();
}
bool valid(std::span<const Map> variants) noexcept {
    if (variants.empty() || variants.size() > device::lane_count)
        return false;
    std::array<bool, device::lane_count> seen{};
    for (const auto& map : variants) {
        if (map.arity != variants.front().arity || !valid(map))
            return false;
        const auto index = static_cast<size_t>(map.lane);
        if (seen[index])
            return false;
        seen[index] = true;
    }
    return !(seen[static_cast<size_t>(Lane::rgba)] && variants.size() != 1);
}
} // namespace hap::gpu

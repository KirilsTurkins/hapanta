#include "core/exact.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstring>
#include "core/wide.hpp"
#include <span>

namespace hap::rt {
namespace {
// Temporary 64-bit limbs. Persistent Integer values keep their two inline
// digits, and long division still uses 32-bit quotient digits.
using Words = std::span<uint64_t>;
using View = std::span<const uint64_t>;
constexpr size_t threshold = 32;

void school(Words z, View x, View y) {
    std::fill(z.begin(), z.end(), 0);
    for (size_t i = 0; i < y.size(); ++i) {
        uint64_t carry = 0;
        const auto scale = y[i];
        if (!scale)
            continue;
        for (size_t j = 0; j < x.size(); ++j) {
            uint64_t hi, lo = wide::multiply(scale, x[j], &hi);
            // Each column fits 128 bits, including the previous
            // column's carry and the existing partial sum.
            hi += wide::add(0, lo, carry, &lo);
            hi += wide::add(0, lo, z[i + j], &z[i + j]);
            carry = hi;
        }
        z[i + x.size()] = carry;
    }
}

View sum(Words out, View a, View b) {
    unsigned char carry = 0;
    for (size_t i = 0; i < a.size(); ++i)
        carry = wide::add(carry, a[i], i < b.size() ? b[i] : 0, &out[i]);
    out[a.size()] = carry;
    return out.first(a.size() + carry);
}

void subtract(Words out, View part) {
    unsigned char borrow = 0;
    size_t i = 0;
    for (; i < part.size(); ++i)
        borrow = wide::subtract(borrow, out[i], part[i], &out[i]);
    while (borrow && i < out.size()) {
        borrow = wide::subtract(borrow, out[i], 0, &out[i]);
        ++i;
    }
    assert(!borrow);
}

void accumulate(Words out, View part) {
    unsigned char carry = 0;
    size_t i = 0;
    for (; i < std::min(out.size(), part.size()); ++i)
        carry = wide::add(carry, out[i], part[i], &out[i]);
    while (carry && i < out.size()) {
        carry = wide::add(carry, out[i], 0, &out[i]);
        ++i;
    }
    assert(!carry && (part.size() <= out.size() ||
                      std::all_of(part.begin() + out.size(), part.end(), [](auto n) { return n == 0; })));
}

// Karatsuba on similarly sized operands. Each level keeps two sums and
// their product in scratch. The other products land directly in z.
// The three recursive calls reuse the same storage beyond this level.
void multiply(Words z, View x, View y, Words scratch) {
    if (y.size() > x.size())
        std::swap(x, y);
    const auto split = (x.size() + 1) / 2;
    if (y.size() < threshold || y.size() <= split) {
        school(z, x, y);
        return;
    }
    auto x0 = x.first(split), y0 = y.first(split);
    auto x1 = x.subspan(split), y1 = y.subspan(split);
    auto low = z.first(2 * split), high = z.subspan(2 * split);
    multiply(low, x0, y0, scratch);
    multiply(high, x1, y1, scratch);
    const auto room = split + 1;
    auto sx = sum(scratch.first(room), x0, x1);
    auto sy = sum(scratch.subspan(room, room), y0, y1);
    auto cross = scratch.subspan(2 * room, sx.size() + sy.size());
    multiply(cross, sx, sy, scratch.subspan(4 * room));
    subtract(cross, low);
    subtract(cross, high);
    accumulate(z.subspan(split), cross);
}

size_t workspace(size_t n) {
    size_t count = 0;
    while (n >= threshold) {
        n = (n + 1) / 2 + 1;
        count += 4 * n;
    }
    return count;
}
} // namespace

Integer Integer::wide_product(const Integer& x, const Integer& y) {
    if (!x.used || !y.used) {
        const auto& wide = !x.used ? y : x;
        auto z = natural(wide.low);
        size_t capacity = wide.used + (wide.used % 2) + 2;
        z.copy_high(wide, capacity);
        z.append_group(!x.used ? x.low : y.low, 0, capacity);
        z.negative = x.negative != y.negative;
        return z;
    }
    const auto m = (x.length() + 1) / 2, n = (y.length() + 1) / 2;
    const auto total = m + n;
    const auto extra = std::min(m, n) < threshold ? 0 : workspace(std::max(m, n));
    std::array<uint64_t, 24> local;
    std::vector<uint64_t> heap;
    if (2 * total + extra > local.size())
        heap.resize(2 * total + extra);
    auto data = heap.empty() ? Words(local) : Words(heap);
    auto unpack = [](const Integer& v, Words dest) {
        dest[0] = v.low;
        dest.back() = 0;
        std::memcpy(dest.data() + 1, v.high.get(), v.used * sizeof(uint32_t));
    };
    unpack(x, data.first(m));
    unpack(y, data.subspan(m, n));
    auto result = data.subspan(total, total);
    multiply(result, data.first(m), data.subspan(m, n), data.subspan(2 * total));
    auto z = natural(result[0]);
    z.negative = x.negative != y.negative;
    z.allocate_high((total - 1) * 2);
    std::memcpy(z.high.get(), result.data() + 1, z.used * sizeof(uint32_t));
    z.trim();
    return z;
}
} // namespace hap::rt

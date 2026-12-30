#include "core/exact.hpp"

#include <algorithm>
#include <array>
#include "core/wide.hpp"
#include <span>

namespace hap::rt {
namespace {
constexpr auto small = [] {
    std::array<uint64_t, 21> values{1};
    for (size_t n = 1; n < values.size(); ++n)
        values[n] = n * values[n - 1];
    return values;
}();

Integer product(std::span<const uint64_t> factors) {
    if (factors.size() == 1)
        return Integer::natural(factors[0]);
    const auto mid = factors.size() / 2;
    return product(factors.first(mid)) * product(factors.subspan(mid));
}

// Legendre's formula applied to n! / (k! (n-k)!). Each power
// contributes zero or one copy of its prime. The retained prime
// powers never exceed n. Avoid constructing either factorial.
Integer dense_choice(uint64_t n, uint64_t k) {
    std::vector<uint8_t> composite(n / 2 + 1);
    std::vector<uint64_t> factors;
    uint64_t word = 1;
    auto visit = [&](uint64_t prime) {
        uint64_t copies = 1;
        for (auto power = prime; power <= n; power *= prime)
            if (n / power > k / power + (n - k) / power)
                copies *= prime;
        uint64_t carry;
        const auto next = wide::multiply(word, copies, &carry);
        if (!carry)
            word = next;
        else {
            factors.push_back(word);
            word = copies;
        }
    };
    visit(2);
    for (uint64_t p = 3; p <= n; p += 2) {
        if (composite[p / 2])
            continue;
        for (auto j = p * p; j <= n; j += 2 * p)
            composite[j / 2] = 1;
        visit(p);
    }
    factors.push_back(word);
    return product(factors);
}

// Products of count consecutive positive integers ending at n.
// Combine nearby factors in one machine word, then balance the
// growing multiprecision products by the number of input terms.
Integer falling(uint64_t n, uint64_t count) {
    if (count > 32) {
        const auto half = count / 2;
        return falling(n, half) * falling(n - half, count - half);
    }
    uint64_t word = 1;
    Integer result = 1;
    for (uint64_t i = 0; i < count; ++i) {
        uint64_t carry;
        const auto low = wide::multiply(word, n - i, &carry);
        if (!carry)
            word = low;
        else {
            result = result * Integer::natural(word);
            word = n - i;
        }
    }
    return result * Integer::natural(word);
}
} // namespace

Integer factorial(uint64_t n) {
    if (n < small.size())
        return Integer::natural(small[n]);
    return falling(n, n);
}

Integer binomial(uint64_t n, uint64_t k) {
    if (k > n)
        return 0;
    k = std::min(k, n - k);
    if (!k)
        return 1;
    if (k == 1)
        return Integer::natural(n);
    if (n < small.size())
        return Integer::natural(small[n] / small[k] / small[n - k]);
    // Bound the odd-only table at 4 MiB, and keep it proportional
    // to the shorter side. p*p and the final power*prime fit in u64.
    if (k >= 128 && n <= 8 * 1024 * 1024 && n <= 16 * k)
        return dense_choice(n, k);
    return divide(falling(n, k), factorial(k)).first;
}
} // namespace hap::rt

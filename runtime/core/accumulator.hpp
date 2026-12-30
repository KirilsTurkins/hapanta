#pragma once

#include "core/exact.hpp"

#include "core/wide.hpp"

namespace hap::rt {
// Each magnitude fits one word. A product fits two, and a size_t count
// of such products fits three. Positive and negative banks avoid signed
// overflow even if the answer only fits after cancellation.
class ExactSum {
    struct Bank {
        uint64_t low = 0, middle = 0, high = 0;
        void add(uint64_t a, uint64_t b) {
            const auto carry = wide::add(0, low, a, &low);
            high += wide::add(carry, middle, b, &middle);
        }
    };
    Bank bank[2];
    Integer rest;

  public:
    explicit ExactSum(int64_t start) : rest(start) {}
    void add(const Integer& x) {
        if (!x.used)
            bank[x.negative].add(x.low, 0);
        else
            rest = rest + x;
    }
    void product(const Integer& x, const Integer& y) {
        if (!x.used && !y.used) {
            uint64_t upper;
            const auto lower = wide::multiply(x.low, y.low, &upper);
            bank[x.negative != y.negative].add(lower, upper);
        } else
            rest = rest + x * y;
    }
    Integer finish() const {
        auto number = [](const Bank& b) { return Integer::words(b.low, b.middle, b.high); };
        return rest + (number(bank[0]) - number(bank[1]));
    }
};
} // namespace hap::rt

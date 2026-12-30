#pragma once
#include <cstdint>

namespace hap::ir {
struct Digits {
    unsigned first = 0, width = 0;
    bool valid(unsigned stride, unsigned maximum) const {
        return width && width <= maximum && first + uint64_t(width) <= stride;
    }
    unsigned radix() const {
        unsigned n = 1;
        for (unsigned i = 0; i < width; ++i)
            n *= 10;
        return n;
    }
};

// One dense histogram over (outer key, category, inner key). The
// category map is min(value, classes-1) after proving all predicates
// equivalent over its final class. Each entry holds a count and sum.
struct DigitGroups {
    unsigned stride = 0, bias = 0, groups = 0, classes = 0, bins = 0;
    Digits group, category, bin, value, factor;
    bool valid() const {
        return stride && stride <= 16 && bias <= 246 && groups && groups <= 100 && classes && classes <= 10 &&
               bins && bins <= 100 && cells() <= 8192 && group.valid(stride, 2) &&
               category.valid(stride, 1) && bin.valid(stride, 2) && value.valid(stride, 4) &&
               (!factor.width || factor.valid(stride, 4));
    }
    unsigned cells() const {
        return groups * classes * bins;
    }
    // With fewer than 2^k rows, the sum of ((amount << k) + 1)
    // has no carry out of its low count field. Even a single bin
    // receiving every row fits in a nonnegative signed word.
    unsigned shift() const {
        uint64_t maximum = (value.radix() - 1) * (factor.width ? factor.radix() - 1 : 1);
        unsigned k = 30;
        while ((maximum + 1) > (uint64_t(INT64_MAX) >> (2 * k)))
            --k;
        return k;
    }
};
} // namespace hap::ir

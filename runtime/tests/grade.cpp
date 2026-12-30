#include "array/keys.hpp"
#include "core/fixed.hpp"

#include <algorithm>
#include <cstring>
#include <bit>
#include <cmath>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>

using namespace hap;
using namespace hap::rt;

extern "C" P hp_order_up(P, P, Site, Site);
extern "C" P hp_order_down(P, P, Site, Site);

static std::mt19937_64 rng(88093351);
static size_t cases = 0, items = 0, partials = 0, ends = 0;

template <class T> void check(Kind kind, const std::vector<T>& data) {
    auto x = stored(kind, data, Shape{{"row", data.size(), {}}});
    for (bool desc : {false, true}) {
        Scope local;
        auto got = permutation(x, desc);
        std::vector<size_t> expected(data.size());
        std::iota(expected.begin(), expected.end(), size_t{});
        std::stable_sort(expected.begin(), expected.end(), [&](size_t l, size_t r) {
            if constexpr (std::is_floating_point_v<T>) {
                if (std::isnan(data[l]))
                    return false;
                if (std::isnan(data[r]))
                    return true;
            }
            return desc ? data[l] > data[r] : data[l] < data[r];
        });
        if (got != expected)
            throw std::runtime_error("unstable permutation");
        auto result = (desc ? hp_order_down : hp_order_up)(&x, &x, "grade", "gather");
        if (result->shape != x.shape)
            throw std::runtime_error("lost axis");
        const auto& sorted = result->template get<std::vector<T>>();
        for (size_t i = 0; i < expected.size(); ++i)
            if (std::memcmp(&sorted[i], &data[expected[i]], sizeof(T)))
                throw std::runtime_error("changed key representation");
        for (auto [head, tail] : {std::pair<size_t, size_t>{0, 0},
                                  {1, 0},
                                  {0, 1},
                                  {1, 1},
                                  {17, 31},
                                  {512, 513},
                                  {513, 512},
                                  {4097, 4096},
                                  {data.size() / 6, data.size() / 6},
                                  {data.size() / 3, 1},
                                  {data.size(), data.size()}}) {
            const auto part = permutation_ends(x, desc, head, tail);
            if (head + tail <= data.size() / 3) {
                if (part.size() != head + tail ||
                    !std::equal(part.begin(), part.begin() + static_cast<ptrdiff_t>(head),
                                expected.begin()) ||
                    !std::equal(part.rbegin(), part.rbegin() + static_cast<ptrdiff_t>(tail),
                                expected.rbegin()))
                    throw std::runtime_error("shared ends differ from full stable sort");
            } else if (part != expected)
                throw std::runtime_error("full grade fallback differs");
            ++ends;
        }
        for (size_t count : {size_t{0}, size_t{1}, size_t{3}, size_t{16}, size_t{17}, size_t{257},
                             size_t{512}, size_t{513}, size_t{4096}, size_t{4097}, data.size() / 3,
                             data.size() / 3 + 1, data.size() / 2, data.size()}) {
            if (count > data.size() || (data.size() > 200000 && count > 4097 && count != data.size() / 3))
                continue;
            for (bool tail : {false, true}) {
                auto k = integer(static_cast<int64_t>(count) * (tail ? -1 : 1));
                auto chosen = partial_permutation(x, desc, &k);
                const auto first = expected.begin() + static_cast<ptrdiff_t>(tail ? data.size() - count : 0);
                if (chosen.size() != count || !std::equal(chosen.begin(), chosen.end(), first))
                    throw std::runtime_error("partial permutation differs from full stable sort");
                ++partials;
            }
        }
        ++cases;
        items += data.size();
    }
}

template <class T> void check_wide(Kind kind) {
    std::vector<T> values(4097);

    for (size_t i = 0; i < values.size(); ++i) {
        auto x = i % 11 ? std::bit_cast<T>(uint64_t(rng())) : std::numeric_limits<T>::max();
        if (i % 7 == 0)
            x = std::numeric_limits<T>::min();
        values[i] = x;
    }
    auto data = stored(kind == Kind::integer ? Kind::i64 : kind, values, vector_shape(values.size()));
    if (kind == Kind::integer)
        data = widen_fixed(data);
    for (const bool desc : {false, true}) {
        std::vector<size_t> expected(values.size());
        std::iota(expected.begin(), expected.end(), size_t{});
        std::stable_sort(expected.begin(), expected.end(), [&](size_t i, size_t j) {
            return desc ? values[i] > values[j] : values[i] < values[j];
        });
        if (expected != permutation(data, desc))
            throw std::runtime_error("wide integer key truncated");
        ++cases;
        items += values.size();
    }
}

int main() try {
    for (size_t n : {0, 1, 2, 7, 31, 255, 256, 257, 1027, 65539}) {
        Flags flags(n);
        Ints ints(n);
        Singles singles(n);
        Doubles doubles(n);
        for (size_t i = 0; i < n; ++i) {
            flags[i] = uint8_t(rng() & 1);
            ints[i] = std::bit_cast<int32_t>(uint32_t(rng()));
            singles[i] = std::bit_cast<float>(uint32_t(rng()));
            doubles[i] = std::bit_cast<double>(uint64_t(rng()));
            if (i % 7 == 0)
                singles[i] = float(doubles[i] = i % 2 ? -0.0 : 0.0);
            if (i % 19 == 0) {
                singles[i] = std::bit_cast<float>(0x7fc00000u | uint32_t(i));
                doubles[i] = std::bit_cast<double>(0xfff8000000000000ull | uint64_t(i));
            }
        }
        check(Kind::flag, flags);
        check(Kind::i32, ints);
        check(Kind::f32, singles);
        check(Kind::f64, doubles);
        for (auto& i : ints)
            i %= 7;
        check(Kind::i32, ints);
        std::sort(ints.begin(), ints.end());
        check(Kind::i32, ints);
    }
    check_wide<int64_t>(Kind::integer);
    check_wide<int64_t>(Kind::i64);
    check_wide<uint64_t>(Kind::u64);

    // Non-divisible partitions across the parallel threshold. The low
    // bits of tied keys vary after a long, uniform high prefix.
    constexpr size_t n = 262147;
    Ints repeated(n);
    Doubles real(n);
    for (size_t i = 0; i < n; ++i) {
        repeated[i] = (i % 5 ? INT32_MIN : INT32_MAX - 31) + int(rng() % 32);
        real[i] = std::bit_cast<double>(uint64_t(rng()));
        if (i % 5 == 0)
            real[i] = i % 2 ? 0.0 : -0.0;
        if (i % 7 == 0)
            real[i] = std::bit_cast<double>(0x7ff8000000000000ull | uint64_t(i));
    }
    check(Kind::i32, repeated);
    check(Kind::f64, real);
    std::cout << cases << " grade cases, " << items << " stable permutation and gather checks, " << partials
              << " partial grade and " << ends << " shared ends comparisons passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

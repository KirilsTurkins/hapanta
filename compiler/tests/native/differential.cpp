#include "native/abi.hpp"
#include "native/guard.hpp"
#include "native/parallel.hpp"
#ifdef _WIN32
#include "native/unwind.hpp"
#endif
#include <iostream>

#include <array>
#include <cmath>
#include <limits>
#include <random>
#include <type_traits>

namespace {
std::mt19937_64 random_bits(314159);
uint64_t calls = 0, checks = 0;

template <class T> T sample(unsigned round) {
    if (round == 0)
        return T(static_cast<int>(random_bits() % 513) - 256) / T(16);
    if (round == 1) {
        const T values[] = {T(0),
                            T(-0.),
                            T(1),
                            T(-1),
                            std::numeric_limits<T>::infinity(),
                            -std::numeric_limits<T>::infinity(),
                            std::numeric_limits<T>::quiet_NaN(),
                            std::numeric_limits<T>::min(),
                            std::numeric_limits<T>::denorm_min(),
                            -std::numeric_limits<T>::denorm_min(),
                            std::numeric_limits<T>::max()};
        return values[random_bits() % std::size(values)];
    }
    using U = std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t>;
    return std::bit_cast<T>(static_cast<U>(random_bits()));
}
template <class T> void compare(T got, T expected, const char* name, size_t n, size_t i) {
    ++checks;
    if (std::memcmp(&got, &expected, sizeof(T)) == 0 || (std::isnan(got) && std::isnan(expected)))
        return;
    std::cerr << name << " n=" << n << " i=" << i << " got " << got << " expected " << expected << '\n';
    throw std::runtime_error("floating-point mismatch");
}
template <class T> T choose(T a, T b, bool maximum) {
    if (std::isnan(a) || std::isnan(b))
        return std::numeric_limits<T>::quiet_NaN();
    if (a == 0 && b == 0) {
        const bool negative =
            maximum ? std::signbit(a) && std::signbit(b) : std::signbit(a) || std::signbit(b);
        return negative ? T(-0.0) : T(0);
    }
    return maximum ? std::max(a, b) : std::min(a, b);
}
template <class T> using Extreme = uint64_t(HAPANTA_CALL*)(const T*, const T*, T*, size_t);
template <class T> void extremes(const std::array<Extreme<T>, 6>& kernels) {
    Guard left, right, result;
    auto dst = result.end<T>(1);
    for (unsigned round = 0; round < 6; ++round) {
        for (size_t n = 0; n <= 1025; ++n) {
            auto a = left.end<T>(n);
            auto b = right.end<T>(n);
            for (size_t i = 0; i < n; ++i) {
                a[i] = sample<T>(round);
                b[i] = round == 3 ? T(0) : round == 4 ? T(-0.0) : round == 5 ? T(4) : sample<T>(round);
            }
            if (n && round >= 3) {
                b[(n * 71 / 97) % n] = round == 3   ? T(-0.0)
                                       : round == 4 ? T(0)
                                                    : std::numeric_limits<T>::signaling_NaN();
            }
            for (size_t op = 0; op < kernels.size(); ++op) {
                if (!kernels[op])
                    continue;
                auto value = [&](size_t i) {
                    const T x = a[i], y = b[i];
                    if (op < 2)
                        return y;
                    if (op == 2)
                        return y * y;
                    if (op == 3)
                        return (x - y) * (x - y);
                    if (op == 4)
                        return a[n - 1] - y;
                    const T s = x + y, d = x - y, p = x * y, q = x / y, r = y / x;
                    return (s * d) + ((p * q) + (r * (x + d)));
                };
                dst[-1] = T(17);
                dst[0] = T(29);
                const T* x = op < 3 ? nullptr : op == 4 && n ? a + n - 1 : a;
                ++calls;
                const auto code = kernels[op](x, b, dst, n);
                ++checks;
                if (dst[-1] != T(17) || code != uint64_t(n == 0) || (!n && dst[0] != T(29)))
                    throw std::runtime_error("invalid extreme status or overwrite");
                if (!n)
                    continue;
                auto expected = value(0);
                for (size_t i = 1; i < n; ++i)
                    expected = choose(expected, value(i), op != 0 && op != 3);
                compare(dst[0], expected, "extreme", n, op);
            }
        }
    }
}

template <class T> using Filter = size_t(HAPANTA_CALL*)(const T*, const T*, T*, size_t);
template <class T> void filters(const std::array<Filter<T>, 7>& kernels) {
    Guard left, right, result, inplace;
    auto t = left.end<T>(1);
    auto run = [&](size_t n, unsigned op) {
        auto x = right.end<T>(n);
        auto y = result.end<T>(n);
        y[-1] = T(121);
        ++calls;
        size_t count = kernels[op](t, x, y, n);
        if (count > n || y[-1] != T(121))
            throw std::runtime_error("filter outside output");
        size_t kept = 0;
        for (size_t i = 0; i < n; ++i) {
            bool yes = op == 0   ? x[i] == *t
                       : op == 1 ? x[i] != *t
                       : op == 2 ? x[i] < *t
                       : op == 3 ? x[i] <= *t
                       : op == 4 ? x[i] > *t
                                 : x[i] >= *t;
            if (yes) {
                ++checks;
                if (kept >= count || std::memcmp(x + i, y + kept, sizeof(T))) {
                    std::cerr << "filter element size=" << sizeof(T) << " n=" << n << " op=" << op
                              << " i=" << i << " kept=" << kept << " count=" << count << '\n';
                    throw std::runtime_error("unstable filter");
                }
                ++kept;
            }
        }
        ++checks;
        if (count != kept)
            throw std::runtime_error("incorrect filter count");
        // A last-use input may become the destination. Hit every
        // compression mask with the input ending at a guard page.
        auto alias = inplace.end<T>(n);
        alias[-1] = T(121);
        if (n)
            std::memcpy(alias, x, n * sizeof(T));
        ++calls;
        ++checks;
        if (kernels[op](t, alias, alias, n) != kept || alias[-1] != T(121) ||
            (kept && std::memcmp(y, alias, kept * sizeof(T))))
            throw std::runtime_error("in-place filter mismatch");
        if (op == 4) {
            ++calls;
            ++checks;
            if (kernels[6](t, x, nullptr, n) != kept)
                throw std::runtime_error("incorrect count-only result");
        }
    };
    constexpr unsigned lanes = 64 / sizeof(T);
    *t = T(0);
    for (unsigned mask = 0; mask < (1u << lanes); ++mask) {
        auto x = right.end<T>(lanes);
        for (unsigned i = 0; i < lanes; ++i)
            x[i] = mask & (1u << i) ? T(i + 1) : T(-1);
        run(lanes, 4);
    }
    for (unsigned round = 0; round < 4; ++round) {
        auto val = [round] {
            if constexpr (std::is_floating_point_v<T>)
                return sample<T>(round);
            else {
                (void)round;
                return std::bit_cast<int32_t>(uint32_t(random_bits()));
            }
        };
        for (size_t n = 0; n <= 1025; ++n) {
            *t = val();
            auto x = right.end<T>(n);
            for (size_t i = 0; i < n; ++i)
                x[i] = i % 11 ? val() : *t;
            for (unsigned op = 0; op < 6; ++op)
                run(n, op);
        }
    }
}

template <class T> void broadcast(Kernel<T>* scaled, Kernel<T>* flipped, Kernel<T>* sum, Kernel<T>* tree) {
    Guard left, right, result;
    for (unsigned round = 0; round < 3; ++round)
        for (size_t n = 0; n <= 1025; ++n) {
            auto a = left.end<T>(n ? 1 : 0), b = right.end<T>(n), out = result.end<T>(n);
            if (n)
                *a = sample<T>(round);
            for (size_t i = 0; i < n; ++i)
                b[i] = sample<T>(round);
            out[-1] = T(12345);
            scaled(a, b, out, n);
            ++calls;
            compare(out[-1], T(12345), "uniform canary", n, n);
            for (size_t i = 0; i < n; ++i)
                compare(out[i], (*a - b[i]) * (*a - b[i]), "scalar left", n, i);
            flipped(a, b, out, n);
            ++calls;
            for (size_t i = 0; i < n; ++i)
                compare(out[i], b[i] / *a, "scalar right", n, i);
            auto p = result.end<T>(1);
            std::vector<T> work(n);
            T total = 0;
            for (size_t i = 0; i < n; ++i) {
                work[i] = (*a - b[i]) * (*a - b[i]);
                total = i ? total + work[i] : work[i];
            }
            sum(a, b, p, n);
            ++calls;
            compare(*p, total, "uniform fold", n, 0);
            for (size_t m = n; m > 1; m = (m + 1) / 2) {
                for (size_t i = 0; i < m / 2; ++i)
                    work[i] = work[2 * i] + work[2 * i + 1];
                if (m % 2)
                    work[m / 2] = work[m - 1];
            }
            tree(a, b, p, n);
            ++calls;
            compare(*p, n ? work[0] : T(0), "uniform pair tree", n, 0);
        }
}

// Force the cache threshold, a mixed page offset, the leading partial
// line and the last masked (or scalar) store. Read all results immediately.
template <class T> void streams(Kernel<T>* square, Kernel<T>* uniform, Kernel<T>* window) {
    constexpr size_t capacity = 32u << 20;
    Guard left(capacity + 4096), right(capacity + 4096), output(capacity + 4096);
    auto l3 = hap::host::topology(hap::host::allowed()).l3;
    auto edge = [l3](size_t buffers) {
        return std::clamp<size_t>(5ull * l3 / (4 * buffers * sizeof(T)), (4u << 20) / sizeof(T),
                                  capacity / sizeof(T));
    };
    const auto both = edge(3), one = edge(2);
    const size_t halo = sizeof(T) == 4 ? 2 : 3;
    auto fill = left.end<T>(one + 128);
    auto data = right.end<T>(one + 128);
    for (size_t i = 0; i < one + 128; ++i) {
        fill[i] = T(int(i % 137) - 68) / T(17);
        data[i] = T(int(i % 151) - 75) / T(29);
    }
    for (auto n : {both - 1, both, both + 3, both + 61}) {
        auto a = left.end<T>(n + 1), b = right.end<T>(n), dst = output.end<T>(n);
        dst[-1] = T(121);
        square(a, b, dst, n);
        ++calls;
        compare(dst[-1], T(121), "streaming map canary", n, n);
        for (size_t i = 0; i < n; ++i)
            compare(dst[i], (a[i] + b[i]) * (a[i] + b[i]), "streaming map", n, i);
    }
    for (auto n : {one - 1, one, one + 7, one + 37}) {
        auto x = left.end<T>(1), b = right.end<T>(n + halo), dst = output.end<T>(n);
        dst[-1] = T(119);
        uniform(x, b, dst, n);
        ++calls;
        compare(dst[-1], T(119), "streaming broadcast canary", n, n);
        for (size_t i = 0; i < n; ++i)
            compare(dst[i], (*x - b[i]) * (*x - b[i]), "streaming broadcast", n, i);
        window(nullptr, b, dst, n + halo);
        ++calls;
        compare(dst[-1], T(119), "streaming window canary", n, n);
        for (size_t i = 0; i < n; ++i) {
            T expected = (b[i] + b[i + 1]) + b[i + 2];
            if constexpr (sizeof(T) == 8)
                expected += b[i + 3];
            compare(dst[i], expected, "streaming window", n, i);
        }
    }
    // Even an exaggerated scheduling hint must never widen the
    // worker's local input or touch output outside its own partition.
    const size_t tile = (256u << 10) / sizeof(T);
    for (size_t n : std::array<size_t, 9>{0, 1, 7, 17, 65, tile - 1, tile, tile + 1, tile + 67}) {
        auto b = right.end<T>(n + halo), dst = output.end<T>(n);
        for (auto extent : {size_t{0}, one, SIZE_MAX}) {
            dst[-1] = T(163);
            if constexpr (sizeof(T) == 4)
                hp_partition_hapanta_Three(nullptr, b, dst, n + halo, extent);
            else
                hp_partition_hapanta_Four(nullptr, b, dst, n + halo, extent);
            ++calls;
            compare(dst[-1], T(163), "partition canary", n, n);
            for (size_t i = 0; i < n; ++i) {
                T expected = (b[i] + b[i + 1]) + b[i + 2];
                if constexpr (sizeof(T) == 8)
                    expected += b[i + 3];
                compare(dst[i], expected, "partition halo", n, i);
            }
        }
    }
    // A caller inside the language can own its last-use input.
    const auto n = both + 11;
    auto a = left.end<T>(n), b = right.end<T>(n), dst = output.end<T>(n);
    square(a, b, dst, n);
    square(a, b, b, n);
    calls += 2;
    for (size_t i = 0; i < n; ++i)
        compare(dst[i], b[i], "streaming in place", n, i);
}

template <class T> void arrays() {
    Guard left, right, result;
    for (unsigned round = 0; round < 4; ++round) {
        for (size_t n = 0; n <= 1025; ++n) {
            auto a = left.end<T>(n), b = right.end<T>(n), out = result.end<T>(n);
            for (size_t i = 0; i < n; ++i) {
                a[i] = sample<T>(round);
                b[i] = sample<T>(round);
            }
            out[-1] = T(12345);
            auto map = [&](const char* name, Kernel<T>* k, auto reference) {
                ++calls;
                k(a, b, out, n);
                compare(out[-1], T(12345), name, n, n);
                for (size_t i = 0; i < n; ++i)
                    compare(out[i], T(reference(a[i], b[i])), name, n, i);
            };
            auto sum = [&](const char* name, Kernel<T>* k, bool energy) {
                auto p = result.end<T>(1);
                ++calls;
                k(energy ? nullptr : a, b, p, n);
                T acc = 0;
                for (size_t i = 0; i < n; ++i) {
                    const T term = (energy ? b[i] : a[i]) * b[i];
                    acc = i ? acc + term : term;
                }
                compare(*p, acc, name, n, 0);
            };
            auto pairwise = [&](Kernel<T>* k, bool energy) {
                auto p = result.end<T>(1);
                p[-1] = T(999);
                ++calls;
                k(energy ? nullptr : a, b, p, n);
                std::vector<T> work(n);
                for (size_t i = 0; i < n; ++i)
                    work[i] = (energy ? b[i] : a[i]) * b[i];
                for (size_t m = n; m > 1; m = (m + 1) / 2) {
                    for (size_t i = 0; i < m / 2; ++i)
                        work[i] = work[2 * i] + work[2 * i + 1];
                    if (m % 2)
                        work[m / 2] = work[m - 1];
                }
                compare(p[-1], T(999), "pairwise canary", n, 0);
                compare(*p, n ? work[0] : T(0), "pairwise sum", n, 0);
            };
            auto window = [&](Kernel<T>* k, size_t width) {
                auto m = n < width ? 0 : n - width + 1;
                auto p = result.end<T>(m);
                p[-1] = T(17);
                ++calls;
                k(nullptr, b, p, n);
                compare(p[-1], T(17), "window canary", n, 0);
                for (size_t i = 0; i < m; ++i) {
                    T acc = b[i];
                    for (size_t j = 1; j < width; ++j)
                        acc = acc + b[i + j];
                    compare(p[i], acc, "window", n, i);
                }
            };
            if constexpr (sizeof(T) == 4) {
                map("Lesser", hapanta_Lesser, [](T x, T y) { return choose(x, y, false); });
                map("Greater", hapanta_Greater, [](T x, T y) { return choose(x, y, true); });
                map("Clip", hapanta_Clip, [](T, T y) { return choose(T(0), choose(T(1), y, false), true); });
                map("DownScale", hapanta_DownScale, [](T, T y) { return y / T(-8) - T(0); });
                map("CappedGap", hapanta_CappedGap,
                    [](T x, T y) { return choose(x, y, false) - choose(T(8), choose(x, y, true), false); });
                map("Bias", hapanta_Bias, [](T x, T y) { return x + y * y; });
                map("Scale", hapanta_Scaled, [](T x, T y) { return (x + y) * y; });
                map("Difference", hapanta_Difference, [](T x, T y) { return x - (y - x); });
                map("Contrast", hapanta_Contrast, [](T x, T y) { return (x - y) / (x + y); });
                map("Length", hapanta_Length, [](T x, T y) { return std::sqrt(x * x + y * y); });
                map("SquareSum", hapanta_SquareSum, [](T x, T y) { return (x + y) * (x + y); });
                map("ReverseGap", hapanta_ReverseGap, [](T x, T y) { return y - x; });
                map("Share", hapanta_Share, [](T x, T y) { return (x + y) * (x + y); });
                map("Pressure", hapanta_Pressure, [](T x, T y) {
                    const T v = x + y, w = x - y, c = x * y, d = x / y, e = y / x;
                    return (v * w) + ((c * d) + (e * (x + w)));
                });
                sum("Dot", hapanta_Dot, false);
                sum("Energy", hapanta_Energy, true);
                pairwise(hapanta_PairDot, false);
                pairwise(hapanta_PairEnergy, true);
                window(hapanta_Three, 3);
            } else {
                map("LesserD", hapanta_LesserD, [](T x, T y) { return choose(x, y, false); });
                map("GreaterD", hapanta_GreaterD, [](T x, T y) { return choose(x, y, true); });
                map("ClipD", hapanta_ClipD,
                    [](T, T y) { return choose(T(-1), choose(T(-0.), y, false), true); });
                map("UpScaleD", hapanta_UpScaleD, [](T, T y) { return (y + T(-0.)) / T(0.125); });
                map("SquareSumD", hapanta_SquareSumD, [](T x, T y) { return (x + y) * (x + y); });
                map("Distance", hapanta_Distance, [](T x, T y) { return std::sqrt(x * x + y * y); });
                map("Offset", hapanta_Offset, [](T x, T y) { return (x + 0.125) - (std::abs(-y) * 2); });
                map("Fraction", hapanta_Fraction, [](T x, T y) { return 1 / x + 1 / y; });
                sum("Pair", hapanta_Pair, false);
                pairwise(hapanta_PairDotD, false);
                window(hapanta_Four, 4);
            }
        }
    }
}

// Guarded arrays above share the same residue modulo 64. Also vary all
// three addresses independently, on either side of the loop threshold.
// A last-use map may legally write back to the exact start of one input.
template <class T> void alignments(Kernel<T>* kernel) {
    constexpr size_t lanes = 64 / sizeof(T);
    constexpr size_t threshold = 2048 / sizeof(T);
    const auto cache = hap::host::topology(hap::host::allowed()).l1_data;
    const size_t fit = std::min<size_t>(cache / 3, 32u << 10) / sizeof(T);
    std::vector<size_t> sizes;
    for (size_t n = threshold - 1; n <= threshold + lanes; ++n)
        sizes.push_back(n);
    constexpr size_t mixed = 4096 / sizeof(T);
    for (auto n : {mixed - 1, mixed, mixed + 1})
        sizes.push_back(n);
    if (fit >= threshold)
        for (auto n : {fit - 1, fit, fit + 1, fit + lanes - 1, fit + lanes})
            sizes.push_back(n);
    constexpr size_t offsets[]{0, 1, lanes / 2, lanes - 1};
    constexpr size_t shifted[][3]{{8, 16, 24}, {24, 16, 8}, {8, 40, 8}, {0, 0, 24}, {16, 48, 32}};
    Guard first, second, output;
    // All mixed combinations of representative offsets, plus every
    // possible common starting lane for the masked alignment prefix.
    for (size_t sample = 0; sample < 64 + lanes + std::size(shifted); ++sample) {
        const auto offset = [&](size_t stream, size_t step) {
            if (sample < 64)
                return offsets[sample / step % 4];
            if (sample < 64 + lanes)
                return sample - 64;
            return shifted[sample - 64 - lanes][stream] / sizeof(T);
        };
        const auto x = offset(0, 16), y = offset(1, 4), z = offset(2, 1);
        for (size_t n : sizes) {
            auto a = reinterpret_cast<T*>(first.mem + 64) + x;
            auto b = reinterpret_cast<T*>(second.mem + 64) + y;
            auto dst = reinterpret_cast<T*>(output.mem + 64) + z;
            auto check = [&](T* target) {
                for (size_t i = 0; i < n; ++i) {
                    a[i] = T(i % 53) - T(17.25);
                    b[i] = T(i % 97) - T(43.125);
                }
                target[-1] = T(121);
                target[n] = T(-101);
                ++calls;
                kernel(a, b, target, n);
                compare(target[-1], T(121), "map left guard", n, n);
                compare(target[n], T(-101), "map right guard", n, n);
                for (size_t i = 0; i < n; ++i) {
                    const T sum = T(i % 53) + T(i % 97) - T(60.375);
                    compare(target[i], sum * sum, "map alignment", n, i);
                }
            };
            check(dst);
            if (z == 0 || sample >= 64)
                check(a);
            if (z == 1 || sample >= 64)
                check(b);
        }
    }
}

template <class T> void matrices(Matrix<T>* kernel) {
    Guard left, right, result;
    for (auto m : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 11u})
        for (auto k : {0u, 1u, 2u, 5u, 9u, 17u, 31u, 65u, 101u})
            for (size_t n = 0; n <= 135; ++n) {
                auto a = left.end<T>(m * k), b = right.end<T>(k * n), out = result.end<T>(m * n);
                for (size_t i = 0; i < m * k; ++i)
                    a[i] = sample<T>(static_cast<unsigned>(n % 3));
                for (size_t i = 0; i < k * n; ++i)
                    b[i] = sample<T>(static_cast<unsigned>(n % 3));
                size_t shape[3]{m, k, n};
                out[-1] = T(301);
                ++calls;
                kernel(a, b, out, shape);
                compare(out[-1], T(301), "matrix canary", n, 0);
                for (size_t i = 0; i < m; ++i)
                    for (size_t j = 0; j < n; ++j) {
                        T expected{};
                        for (size_t p = 0; p < k; ++p) {
                            const T product = a[i * k + p] * b[p * n + j];
                            expected = p ? expected + product : product;
                        }
                        compare(out[i * n + j], expected, "matrix", n, i * n + j);
                    }
            }
}

template <class T> void rows(Matrix<T>* sum, Matrix<T>* squares, Matrix<T>* product) {
    Guard left, right, result;
    for (size_t m : {0u, 1u, 2u, 3u, 4u, 5u, 7u, 8u, 9u, 15u, 16u, 17u, 31u, 32u, 33u, 65u}) {
        for (size_t k = 0; k <= 257; ++k) {
            auto a = left.end<T>(m * k), b = right.end<T>(k), out = result.end<T>(m);
            const size_t shape[]{m, k, 1};
            for (unsigned round = 0; round < 3; ++round) {
                for (size_t i = 0; i < m * k; ++i)
                    a[i] = sample<T>(round);
                for (size_t i = 0; i < k; ++i)
                    b[i] = sample<T>(round);
                if (m && k && !round)
                    std::fill_n(a, k, -T(0));
                for (unsigned op = 0; op < 3; ++op) {
                    out[-1] = T(137);
                    ++calls;
                    if (op == 0)
                        sum(nullptr, a, out, shape);
                    if (op == 1)
                        squares(nullptr, a, out, shape);
                    if (op == 2)
                        product(a, b, out, shape);
                    compare(out[-1], T(137), "row canary", k, m);
                    for (size_t i = 0; i < m; ++i) {
                        T total = 0;
                        for (size_t j = 0; j < k; ++j) {
                            const T x = a[i * k + j];
                            const T term = op == 0 ? x : x * (op == 1 ? x : b[j]);
                            total = j ? total + term : term;
                        }
                        compare(out[i], total,
                                op == 0   ? "row sum"
                                : op == 1 ? "row squares"
                                          : "matvec",
                                k, i);
                    }
                }
            }
        }
    }
}

template <class T> void paired_rows(const std::array<Matrix<T>*, 5>& code) {
    Guard left, right, result;
    for (size_t m : {0u, 1u, 2u, 3u, 4u, 5u, 7u, 8u, 9u, 15u, 16u, 17u, 31u, 32u, 33u, 65u}) {
        for (size_t k = 0; k <= 257; ++k) {
            auto a = left.end<T>(m * k), b = right.end<T>(m * k), out = result.end<T>(m);
            const size_t shape[]{m, k};
            for (unsigned round = 0; round < 3; ++round) {
                for (size_t i = 0; i < m * k; ++i) {
                    a[i] = sample<T>(round);
                    b[i] = sample<T>(round);
                }
                if (m && k && !round) {
                    std::fill_n(a, k, -T(0));
                    std::fill_n(b, k, T(1));
                }
                for (unsigned op = 0; op < code.size(); ++op) {
                    out[-1] = T(137);
                    ++calls;
                    code[op](a, b, out, shape);
                    compare(out[-1], T(137), "paired rows canary", k, m);
                    for (size_t i = 0; i < m; ++i) {
                        T total = 0;
                        for (size_t j = 0; j < k; ++j) {
                            const T x = a[i * k + j], y = b[i * k + j];
                            const T term = op == 0   ? x * y
                                           : op == 1 ? (x - y) * (x - y)
                                           : op == 2 ? y - x
                                           : op == 3 ? y / x
                                                     : x + y;
                            total = j ? total + term : term;
                        }
                        compare(out[i], total, "paired rows", k, i);
                    }
                }
            }
        }
    }
}

template <class T, class Producer> void columns(Matrix<T>* kernel, bool scan, bool binary, Producer compute) {
    // A few long matrix cases must also cross the largest 1 MiB
    // switching threshold for sum kernels on CPUs with a large L2.
    const size_t room = scan ? Guard::capacity : 3u << 20;
    Guard left(room), right(room), result;
    std::vector<size_t> widths;
    for (size_t j = 0; j <= 135; ++j)
        widths.push_back(j);
    for (size_t width : {160u, 256u, 512u, 1024u, 2048u})
        widths.insert(widths.end(), {width - 1, width, width + 1});
    for (size_t m : {0u, 1u, 2u, 3u, 5u, 9u, 19u, 67u, 121u, 131u, 257u, 1024u})
        for (size_t n : widths) {
            const bool extra =
                !scan && m == 1024 &&
                ((n >= 79 && n <= 81) || (n >= 159 && n <= 161) || (n >= 255 && n <= 257) || n == 511);
            if (m * n > ((extra ? room : Guard::capacity) - 16) / sizeof(T))
                continue;
            const size_t dims[]{m, n};
            auto a = left.end<T>(m * n), b = right.end<T>(m * n), out = result.end<T>(scan ? m * n : n);
            for (size_t i = 0; i < m * n; ++i) {
                a[i] = sample<T>(static_cast<unsigned>(n % 3));
                b[i] = sample<T>(static_cast<unsigned>(n % 3));
            }
            out[-1] = T(137);
            ++calls;
            kernel(binary ? a : nullptr, b, out, dims);
            compare(out[-1], T(137), "axis canary", n, 0);
            for (size_t j = 0; j < n; ++j) {
                T total = 0;
                for (size_t i = 0; i < m; ++i) {
                    const size_t p = i * n + j;
                    const T term = compute(a[p], b[p]);
                    total = i ? total + term : term;
                    if (scan)
                        compare(out[p], total, "axis scan", n, p);
                }
                if (!scan)
                    compare(out[j], total, "axis sum", n, j);
            }
        }
}

bool fits(int64_t x) {
    return x >= INT32_MIN && x <= INT32_MAX;
}
void checked_folds() {
    Guard source, sums, prefix;
    auto run = [&](size_t n) {
        auto x = source.end<int32_t>(n);
        auto total = sums.end<int32_t>(1), scan = prefix.end<int32_t>(n);
        total[-1] = scan[-1] = 123456;
        const auto a = hapanta_TotalI(nullptr, x, total, n);
        const auto b = hapanta_RunningI(nullptr, x, scan, n);
        calls += 2;
        if (total[-1] != 123456 || scan[-1] != 123456)
            throw std::runtime_error("checked fold overwrite");
        int64_t expected = 0;
        for (size_t i = 0; i < n; ++i) {
            expected += x[i];
            ++checks;
            if (!fits(expected)) {
                if (a != ((uint64_t(i) << 16) | 1) || a != b)
                    throw std::runtime_error("checked fold fault index");
                return;
            }
            if (!b && scan[i] != expected)
                throw std::runtime_error("checked prefix differs");
        }
        ++checks;
        if (a || b || *total != expected)
            throw std::runtime_error("checked total differs");
    };
    for (size_t n = 0; n <= 2049; ++n) {
        auto x = source.end<int32_t>(n);
        for (size_t i = 0; i < n; ++i)
            x[i] = static_cast<int32_t>(random_bits() % 200001) - 100000;
        run(n);
        for (size_t i = 0; i < n; ++i)
            x[i] = i % 2 ? -(1 << 24) : (1 << 24) - 1;
        run(n);
        for (size_t i = 0; i < n; ++i)
            x[i] = std::bit_cast<int32_t>(static_cast<uint32_t>(random_bits()));
        run(n);
    }
    // A wide, valid random walk crosses every pack. Force an overflow
    // and cancellation on either side of each 16/64/256 boundary.
    for (size_t length : {64u, 65u, 255u, 256u, 257u, 512u, 1025u, 16383u}) {
        auto items = source.end<int32_t>(length);
        for (size_t i = 0; i < length; ++i) {
            items[i] = i % 2 ? -items[i - 1] : static_cast<int32_t>(random_bits() & INT32_MAX);
        }
        run(length);
        for (size_t j : {15u, 16u, 17u, 63u, 64u, 65u, 255u, 256u, 257u, 511u, 512u}) {
            if (j + 1 >= length)
                continue;
            for (int32_t sign : {-1, 1}) {
                std::fill_n(items, length, 0);
                items[0] = sign > 0 ? INT32_MAX : INT32_MIN;
                items[j] = sign;
                items[j + 1] = -sign;
                run(length);
            }
        }
    }
    const size_t n = 257;
    auto x = source.end<int32_t>(n);
    for (size_t i = 1; i < n - 1; ++i) {
        for (auto sign : {1, -1}) {
            std::fill_n(x, n, 0);
            x[i - 1] = sign > 0 ? INT32_MAX : INT32_MIN;
            x[i] = sign;
            x[i + 1] = -sign; // final mathematical total fits
            run(n);
        }
    }
    for (int32_t carry :
         {-(1 << 30) - 1, -(1 << 30), -(1 << 30) + 1, (1 << 30) - 1, (1 << 30), (1 << 30) + 1}) {
        for (int32_t item :
             {-(1 << 24) - 1, -(1 << 24), -(1 << 24) + 1, (1 << 24) - 1, (1 << 24), (1 << 24) + 1}) {
            std::fill_n(x, n, 0);
            std::fill_n(x, 128, carry / 128);
            x[0] += carry % 128;
            std::fill_n(x + 128, 64, item);
            run(n);
        }
    }
}

// A zero step count copies even signaling NaNs byte for byte. Positive
// counts have the normal floating equality rule including signed zeros.
// Both buffers end immediately before an inaccessible page.
template <class T, class F>
void iteration(const char* label, void(HAPANTA_CALL* code)(size_t, const T*, T*, size_t), F step) {
    Guard source, target;
    for (size_t n = 0; n <= 257; ++n) {
        auto x = source.end<T>(n);
        auto y = target.end<T>(n);
        std::vector<T> input(n), expected(n);
        for (unsigned r = 0; r < 3; ++r) {
            for (auto& value : input)
                value = sample<T>(r);
            if (r == 1 && n)
                input.back() = std::numeric_limits<T>::signaling_NaN();
            for (unsigned steps : {0u, 1u, 2u, 3u, 9u, 65u}) {
                expected = input;
                for (auto& v : expected)
                    for (unsigned j = 0; j < steps; ++j)
                        v = step(v);
                for (bool reuse : {false, true}) {
                    x[-1] = T(17);
                    y[-1] = T(19);
                    if (n) {
                        std::memcpy(x, input.data(), n * sizeof(T));
                        std::memset(y, 0x55, n * sizeof(T));
                    }
                    auto* dest = reuse ? x : y;
                    ++calls;
                    code(steps, x, dest, n);
                    if (x[-1] != T(17) || y[-1] != T(19) ||
                        (!reuse && n && std::memcmp(x, input.data(), n * sizeof(T))))
                        throw std::runtime_error("invalid iteration write");
                    if (!steps && n && std::memcmp(dest, input.data(), n * sizeof(T)))
                        throw std::runtime_error("zero steps changed the input");
                    for (size_t i = 0; i < n; ++i)
                        compare(dest[i], expected[i], label, n, i);
                }
            }
        }
    }
}

template <class T> T retained(T x) {
    const T a = 1 + x, b = 2 + x, c = 3 + x, d = 4 + x, e = 5 + x;
    const auto first = (((a + b) + c) + d) + e;
    return (((((first + a) + b) + c) + d) + e) / 16;
}
void iterations() {
    iteration("increment", hapanta_Increment, [](float x) { return 0.25f + x; });
    iteration("relax", hapanta_Relax, [](float x) { return (0.5f * x) + 1.f; });
    iteration("relax double", hapanta_RelaxD, [](double x) { return (0.5 * x) + 1.; });
    iteration("share", hapanta_Twin, [](float x) { return (0.25f * x) + ((0.25f * x) + 1.f); });
    iteration("schedule", hapanta_Reorder, [](float x) {
        return ((((((1.f + x) + (2.f + x)) + (3.f + x)) + (4.f + x)) + (5.f + x)) + (6.f + x)) / 8.f;
    });
    iteration("retain", hapanta_Retain, retained<float>);
    iteration("retain double", hapanta_RetainD, retained<double>);
    iteration("identity", hapanta_Unchanged, [](float x) { return x; });
    iteration("toggle", hapanta_Toggle, [](double x) { return -x; });
    iteration("constant", hapanta_ResetD, [](double) { return -3.25; });
    iteration("roots", hapanta_Roots, [](float x) { return std::sqrt(std::abs(x)); });
    iteration("flip", hapanta_FlipD, [](double x) { return 1. - x; });
    iteration("reciprocal", hapanta_Reciprocal, [](float x) { return 1.f / x; });
    iteration("clip", hapanta_Clipped, [](float x) { return choose(0.f, choose(x, 1.f, false), true); });
    iteration("low", hapanta_LowD, [](double x) { return choose(x, -x, false); });
    iteration("high", hapanta_HighD, [](double x) { return choose(x, std::abs(x), true); });
    iteration("orbit", hapanta_Orbit, [](float x) { return (3.75f * x) * (1.f - x); });
}

void integer_alignments(unsigned second_add) {
    Guard left, right, result;
    for (size_t n : {511u, 512u, 513u, 2048u}) {
        for (size_t offset = 0; offset < 16; ++offset) {
            for (size_t shift : {0u, 1u, 8u}) {
                auto a = left.end<int32_t>(n + offset), b = right.end<int32_t>(n + offset + shift);
                auto out = result.end<int32_t>(n + offset);
                std::fill_n(a, n, 13);
                std::fill_n(b, n, 7);
                out[-1] = -1;
                if (offset)
                    out[n] = -2;
                ++calls;
                if (hapanta_TimesPlus(a, b, out, n) || out[-1] != -1 || (offset && out[n] != -2))
                    throw std::runtime_error("checked map boundary");
                for (size_t i = 0; i < n; ++i) {
                    ++checks;
                    if (out[i] != 98)
                        throw std::runtime_error("checked map misaligned");
                }
                for (size_t pos : {size_t{0}, offset, offset + 1, offset + 16, n - 1}) {
                    b[pos] = INT32_MAX - 1;
                    ++calls;
                    if (hapanta_Step(nullptr, b, out, n) != ((pos << 16) | second_add))
                        throw std::runtime_error("fault during alignment prefix or tail");
                    b[pos] = 7;
                }
            }
        }
    }
}
void integer_tests(unsigned second_add) {
    Guard left, right, result;
    for (size_t n = 0; n <= 129; ++n) {
        auto a = left.end<int32_t>(n), b = right.end<int32_t>(n), out = result.end<int32_t>(n);
        auto verify = [&](Checked* code, auto expected, const char* title) {
            ++calls;
            out[-1] = 1234567;
            auto failure = code(a, b, out, n);
            if (out[-1] != 1234567)
                throw std::runtime_error("integer output underwrite");
            for (size_t i = 0; i < n; ++i) {
                ++checks;
                int64_t v = expected(int64_t(a[i]), int64_t(b[i]));
                if (!fits(v)) {
                    if (!failure || (failure >> 16) != i || !(failure & 65535)) {
                        std::cerr << title << " n=" << n << " first failure=" << (failure >> 16)
                                  << " expected " << i << '\n';
                        throw std::runtime_error("wrong first fault");
                    }
                    return;
                }
                if (!failure && out[i] != v)
                    throw std::runtime_error(std::string("wrong value from ") + title);
            }
            if (failure)
                throw std::runtime_error("spurious overflow");
        };
        auto test = [&] {
            verify(hapanta_FloorI, [](auto x, auto y) { return std::min(x, y); }, "lower");
            verify(hapanta_CeilingI, [](auto x, auto y) { return std::max(x, y); }, "upper");
            verify(hapanta_AbsI, [](auto, auto y) { return std::abs(y); }, "absolute");
            verify(hapanta_SignI, [](auto, auto y) { return (y > 0) - (y < 0); }, "sign");
            verify(hapanta_BitsI, [](auto x, auto y) { return (x & ~y) | (42 ^ y); }, "bitwise");
            verify(hapanta_BlendI, [](auto x, auto y) { return (x & y) ^ (~x & 5); }, "blend");
            verify(
                hapanta_LimitedI, [](auto x, auto y) { return std::abs(std::min(x, y)) + 1; },
                "bounded absolute");
            verify(hapanta_Add, [](auto x, auto y) { return x + y; }, "add");
            verify(hapanta_Sub, [](auto x, auto y) { return x - y; }, "sub");
            verify(hapanta_Mul, [](auto x, auto y) { return x * y; }, "mul");
            verify(hapanta_SquareInt, [](auto, auto y) { return y * y; }, "square");
            verify(
                hapanta_TimesPlus, [](int64_t x, int64_t y) { return fits(x * y) ? x * y + y : INT64_MAX; },
                "multiply then add");
            verify(
                hapanta_PairSquares,
                [](int64_t x, int64_t y) { return fits(x * x) && fits(y * y) ? x * x + y * y : INT64_MAX; },
                "two widened products");
            verify(
                hapanta_CheckedChain,
                [](int64_t x, int64_t y) {
                    if (!fits(x + y) || !fits(x - y) || !fits(x * y) || !fits(x + 7))
                        return INT64_MAX;
                    auto first = (x + y) * (x - y), second = x * y - (x + 7);
                    return fits(first) && fits(second) ? first + second : INT64_MAX;
                },
                "multiple live checked terms");
            verify(hapanta_Double, [](auto, auto y) { return y + y; }, "double");
            verify(hapanta_Neg, [](auto, auto y) { return -y; }, "negate");
            verify(hapanta_Step, [](auto, auto y) { return y + 2; }, "step");
            verify(
                hapanta_Compound,
                [](int64_t x, int64_t y) {
                    return !fits(x - y) || !fits(x + y) ? INT64_MAX : (x + y) - (x - y);
                },
                "compound");
        };
        for (size_t i = 0; i < n; ++i) {
            a[i] = static_cast<int>(i);
            b[i] = 2;
        }
        test();
        for (size_t lane = 0; lane < n; ++lane) {
            for (auto sign : {1, -1}) {
                a[lane] = sign * 2;
                b[lane] = sign > 0 ? INT32_MAX : INT32_MIN;
                test();
                b[lane] = sign > 0 ? INT32_MIN : INT32_MAX;
                test();
                a[lane] = 1;
                b[lane] = 2;
            }
        }
        for (size_t i = 0; i < n; ++i) {
            a[i] = int32_t(random_bits() % 92681) - 46340;
            b[i] = int32_t(random_bits() % 92681) - 46340;
        }
        test();
        constexpr int32_t bounds[] = {INT32_MIN, -46341, -46340, -1, 0, 1, 46340, 46341, INT32_MAX};
        for (auto x : bounds)
            for (auto y : bounds)
                if (n >= 8) {
                    const size_t j = random_bits() % n;
                    const auto prior = a[j], other = b[j];
                    a[j] = x;
                    b[j] = y;
                    verify(hapanta_Mul, [](auto l, auto r) { return l * r; }, "boundary product");
                    a[j] = prior;
                    b[j] = other;
                }
        for (size_t i = 0; i < n; ++i) {
            a[i] = std::bit_cast<int32_t>(uint32_t(random_bits()));
            b[i] = std::bit_cast<int32_t>(uint32_t(random_bits()));
        }
        test();
        if (n >= 2) {
            b[0] = INT32_MAX - 1;
            b[1] = INT32_MAX;
            ++calls;
            const auto code = hapanta_Step(nullptr, b, out, n);
            if (code != second_add)
                throw std::runtime_error("wrong step in cell-first overflow");
        }
    }
}
} // namespace
int main(int argc, char** argv) try {
    host_check();
#ifdef _WIN32
    if (argc == 4 && std::string_view(argv[1]) == "--unwind") {
        unwind_test::panel(reinterpret_cast<DWORD64>(&hapanta_Matrix) + std::stoul(argv[2]));
        unwind_test::panel(reinterpret_cast<DWORD64>(&hapanta_MatrixD) + std::stoul(argv[3]));
        std::cout << "20 matrix prologue unwind checks passed\n";
        return 0;
    }
#endif
    if (argc > 1 && std::string_view(argv[1]) == "--parallel")
        return parallel_test::run();
    streams<float>(hapanta_SquareSum, hapanta_Deviations, hapanta_Three);
    streams<double>(hapanta_SquareSumD, hapanta_DeviationsD, hapanta_Four);
    arrays<float>();
    arrays<double>();
    alignments<float>(hapanta_SquareSum);
    alignments<double>(hapanta_SquareSumD);
    rows<float>(hapanta_Rows, hapanta_NormRows, hapanta_Matrix);
    rows<double>(hapanta_RowsD, hapanta_NormRowsD, hapanta_MatrixD);
    paired_rows<float>(
        {hapanta_DotRows, hapanta_GapRows, hapanta_ReverseRows, hapanta_RatioRows, hapanta_AddRows});
    paired_rows<double>(
        {hapanta_DotRowsD, hapanta_GapRowsD, hapanta_ReverseRowsD, hapanta_RatioRowsD, hapanta_AddRowsD});
    matrices<float>(hapanta_Matrix);
    matrices<double>(hapanta_MatrixD);
    columns<float>(hapanta_Columns, false, false, [](float, float y) { return y; });
    columns<double>(hapanta_ColumnsD, false, false, [](double, double y) { return y * y; });
    columns<float>(hapanta_DotColumns, false, true, [](float x, float y) { return x * y; });
    columns<double>(hapanta_GapColumnsD, false, true, [](double x, double y) { return (x - y) * (x - y); });
    columns<float>(hapanta_Running, true, true, [](float x, float y) { return x * y; });
    columns<double>(hapanta_RunningD, true, true, [](double x, double y) { return x - y; });
    columns<float>(hapanta_RunningWide, true, true, [](float x, float y) {
        const auto a = x + y, b = x - y, c = x * y, d = x / y, e = y / x;
        return (a * b) + ((c * d) + (e * (x + b)));
    });
    broadcast<float>(hapanta_Deviations, hapanta_DivideBy, hapanta_DeviationsTotal, hapanta_DeviationsTree);
    broadcast<double>(hapanta_DeviationsD, hapanta_DivideByD, hapanta_DeviationsTotalD,
                      hapanta_DeviationsTreeD);
    const auto second_add = argc == 3 && std::string_view(argv[1]) == "--step-code"
                                ? static_cast<unsigned>(std::stoul(argv[2]))
                                : 4u;
    integer_tests(second_add);
    integer_alignments(second_add);
    checked_folds();
    filters<float>({hapanta_EqualF, hapanta_NotEqualF, hapanta_BelowF, hapanta_AtMostF, hapanta_AboveF,
                    hapanta_AtLeastF, hapanta_CountF});
    filters<double>({hapanta_EqualD, hapanta_NotEqualD, hapanta_BelowD, hapanta_AtMostD, hapanta_AboveD,
                     hapanta_AtLeastD, hapanta_CountD});
    filters<int32_t>({hapanta_EqualI, hapanta_NotEqualI, hapanta_BelowI, hapanta_AtMostI, hapanta_AboveI,
                      hapanta_AtLeastI, hapanta_CountI});
    extremes<float>({hapanta_Minimum, hapanta_Maximum, hapanta_Peak, hapanta_LeastError, hapanta_Highest,
                     hapanta_PeakWide});
    extremes<double>(
        {hapanta_MinimumD, hapanta_MaximumD, hapanta_PeakD, hapanta_LeastErrorD, hapanta_HighestD, nullptr});
    iterations();
    std::cout << calls << " native calls and " << checks << " comparisons passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

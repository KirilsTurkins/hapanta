#pragma once

#include "core/gram.hpp"
#include "core/tree.hpp"
#include "native/abi.hpp"

#include <atomic>
#include <limits>

namespace parallel_test {
inline void check(bool valid, const char* message) {
    if (!valid)
        throw std::runtime_error(message);
}

inline void partitions() {
    // Every logical cell is covered exactly once. Validate the worker FP
    // mode and recover the first failing region in logical source order.
    for (size_t n : {1u, 37u, 65u, 101u, 4097u}) {
        std::vector<std::atomic<int>> touched(n);
        std::atomic<bool> bad = false;
        std::atomic<unsigned> calls = 0;
        auto code = hap::work::split(n, 2, 16, [&](size_t i, size_t len) noexcept -> uint64_t {
            ++calls;
            if ((_mm_getcsr() & 0xffc0u) != 0x1f80u || !len || i % 16 || i + len > n ||
                (i + len != n && len % 16)) {
                bad = true;
                return 0;
            }
            for (size_t j = i; j < i + len; ++j)
                ++touched[j];
            return i + 1;
        });
        check(!bad && code == 1 && calls >= 1 && calls <= hap::work::capacity(), "invalid partition");
        for (auto& i : touched)
            check(i == 1, "gap or overlap");
    }
}
inline void maps() {
    constexpr size_t n = 4'194'323;
    std::vector<float> a(n), b(n), result(n);
    for (size_t i = 0; i < n; ++i) {
        a[i] = float(i % 1024) / 8;
        b[i] = float(i % 39) / 4;
    }
    hap::loops::map(hp_partition_hapanta_Bias, a.data(), b.data(), result.data(), n);
    for (size_t i = 0; i < n; ++i)
        check(result[i] == a[i] + b[i] * b[i], "parallel map");
    const float ref = 2.5f;
    hap::loops::map(hp_partition_hapanta_Deviations, &ref, b.data(), result.data(), n, 0, true);
    for (size_t i = 0; i < n; ++i)
        check(result[i] == (ref - b[i]) * (ref - b[i]), "fixed broadcast pointer");
    result.back() = result[n - 2] = -1;
    hap::loops::map(hp_partition_hapanta_Three, static_cast<float*>(nullptr), b.data(), result.data(), n - 2,
                    2);
    for (size_t i = 0; i + 2 < n; ++i)
        check(result[i] == (b[i] + b[i + 1]) + b[i + 2], "window halo");
    check(result.back() == -1 && result[n - 2] == -1, "window overrun");
    hap::loops::map(hp_partition_hapanta_Scaled, a.data(), b.data(), b.data(), n);
    for (size_t i = 0; i < n; ++i) {
        auto y = float(i % 39) / 4;
        check(b[i] == (a[i] + y) * y, "in-place map");
    }
}
template <class T> void trees(Kernel<T>* dot, Kernel<T>* deviations) {
    constexpr size_t limit = (4u << 20) / sizeof(T);
    std::vector<T> a(limit * 4 + 33), b(a.size());
    const T center = T(-1) / T(3);
    for (size_t i = 0; i < a.size(); ++i) {
        a[i] = T(int(i % 157) - 78) / T(13);
        b[i] = T(int(i % 61) - 30) / T(23);
        if (i % 531 == 17)
            b[i] *= T(1e8);
    }
    auto compare = [&](size_t n, Kernel<T>* code, bool uniform) {
        const auto x = uniform ? &center : a.data();
        T reference = T(123), actual = T(312);
        code(x, b.data(), &reference, n);
        hap::loops::pairwise(code, x, b.data(), &actual, n, uniform);
        check(!std::memcmp(&actual, &reference, sizeof(T)), "pairwise reduction order");
    };
    for (size_t n : {size_t(0), size_t(1), limit - 1, limit, limit + 1, limit + 2, limit + 7, limit + 65,
                     limit + limit / 4 + 19, 2 * limit - 1, 2 * limit + 1, 3 * limit + 31, 4 * limit + 33}) {
        compare(n, dot, false);
        compare(n, deviations, true);
    }
    std::fill(a.begin(), a.end(), T(-0.0));
    std::fill(b.begin(), b.end(), T(1));
    compare(a.size(), dot, false);
    a[limit / 2] = std::numeric_limits<T>::infinity();
    a.back() = -a[limit / 2];
    compare(a.size(), dot, false);
    a.back() = std::numeric_limits<T>::quiet_NaN();
    compare(a.size(), dot, false);
}
template <class T> void cache_boundary(Kernel<T>* dot) {
    // Limit each test allocation to 32 MiB on hosts with a very large
    // shared cache. The development CPU crosses the guard at 24 MiB.
    const auto l3 = hap::host::topology(hap::host::allowed()).l3;
    if (!l3)
        return;
    const auto edge = std::clamp<size_t>(l3 / sizeof(T), 4096, (32u << 20) / sizeof(T));
    std::vector<T> a(edge + 1), b(edge + 1), work(edge + 1);
    for (size_t i = 0; i <= edge; ++i) {
        a[i] = T(int(i % 137) - 68) / T(17);
        b[i] = T(int(i % 151) - 75) / T(29);
        if (i % 43 == 7)
            b[i] *= T(1e11);
    }
    for (size_t n : {edge - 1, edge, edge + 1}) {
        for (size_t i = 0; i < n; ++i)
            work[i] = a[i] * b[i];
        for (size_t m = n; m > 1; m = (m + 1) / 2) {
            for (size_t i = 0; i < m / 2; ++i)
                work[i] = work[2 * i] + work[2 * i + 1];
            if (m % 2)
                work[m / 2] = work[m - 1];
        }
        T answer{};
        dot(a.data(), b.data(), &answer, n);
        check(!std::memcmp(&answer, work.data(), sizeof(T)), "pairwise schedule boundary");
    }
}
inline void faults() {
    constexpr size_t n = 2'097'171;
    std::vector<int32_t> b(n, 21), out(n);
    auto run = [&] { return hap::loops::checked(hapanta_Step, nullptr, b.data(), out.data(), n); };
    check(!run(), "checked map success");
    for (auto i : out)
        check(i == 23, "checked map result");
    b.back() = INT32_MAX;
    check(run() >> 16 == n - 1, "last lane");
    b[1'171'331] = INT32_MAX - 1;
    for (unsigned i = 0; i < 10; ++i)
        check(run() == ((uint64_t{1'171'331} << 16) | 4), "global fault index");
    b[0] = INT32_MAX - 1;
    b[1] = INT32_MAX;
    check(run() == 4, "first operation in first failing cell");
}
inline void matrix() {
    constexpr size_t m = 271, k = 257, n = 259;
    std::vector<float> a(m * k), b(k * n), c(m * n);
    for (size_t i = 0; i < m * k; ++i)
        a[i] = float(int(i % 137) - 68) / 31;
    for (size_t j = 0; j < n * k; ++j)
        b[j] = float(int(j % 101) - 50) / 41;
    hap::loops::matrix(hapanta_Matrix, a.data(), b.data(), c.data(), m, k, n);
    for (size_t i = 0; i < m; ++i)
        for (size_t j = 0; j < n; ++j) {
            float total = a[i * k] * b[j];
            for (size_t t = 1; t < k; ++t)
                total = total + a[i * k + t] * b[t * n + j];
            check(std::bit_cast<uint32_t>(c[i * n + j]) == std::bit_cast<uint32_t>(total),
                  "contraction order");
        }
}
// Compare every result bit with a scalar row-dot-row calculation,
// including unaligned final panels and different worker limits.
template <class T> void gram(Matrix<T>* code) {
    for (auto [m, k] : {std::pair{0u, 37u},
                        {3u, 0u},
                        {1u, 15u},
                        {7u, 2u},
                        {31u, 1u},
                        {32u, 37u},
                        {33u, 15u},
                        {63u, 35u},
                        {64u, 65u},
                        {65u, 61u},
                        {95u, 23u},
                        {96u, 4u},
                        {97u, 127u},
                        {127u, 31u},
                        {129u, 1u},
                        {255u, 113u},
                        {257u, 259u},
                        {521u, 151u}}) {
        std::vector<T> input(m * k), output(m * m + 2, T(0));
        for (size_t i = 0; i < input.size(); ++i)
            input[i] = T(int((i * i + i * 31 + 1) % 127) - 64) / T(19);
        if (k == 1)
            input[m - 1] = -T(0);
        output[0] = T(123);
        output.back() = T(312);
        hap::loops::gram(code, input.data(), output.data() + 1, m, k);
        check(output[0] == T(123) && output.back() == T(312), "Gram matrix write past output");
        for (size_t i = 0; i < m; ++i)
            for (size_t j = 0; j < m; ++j) {
                T dot = 0;
                for (size_t t = 0; t < k; ++t) {
                    T term = input[i * k + t] * input[j * k + t];
                    dot = t ? dot + term : term;
                }
                check(!std::memcmp(&output[1 + i * m + j], &dot, sizeof(T)), "Gram matrix order");
            }
    }
}

template <class T> void products(Matrix<T>* code) {
    // All four schedules can be requested directly so the host cache
    // threshold and worker limit never hide an untested branch.
    struct Shape {
        size_t m, k, n;
    };
    for (auto [m, k, n] : {Shape{1, 1, 1},
                           {4, 3, 7},
                           {37, 9, 32},
                           {65, 11, 65},
                           {97, 133, 129},
                           {191, 97, 195},
                           {195, 384, 512},
                           {49, 1025, 513}}) {
        std::vector<T> a(m * k), b(k * n), bt(k * n), g(m * m), at(m * k);
        std::vector<T> output(m * n + 2, T(71)), reference(m * n);
        for (size_t i = 0; i < a.size(); ++i)
            a[i] = T(int(i % 131) - 65) / T(37);
        for (size_t i = 0; i < b.size(); ++i)
            b[i] = T(int(i % 93) - 26) / T(97);
        if (k == 1)
            a[0] = -T(0);
        hap::loops::transpose(bt.data(), b.data(), k, n);
        hap::loops::transpose(at.data(), a.data(), m, k);
        for (size_t i = 0; i < m; ++i)
            for (size_t j = 0; j < n; ++j) {
                T dot = a[i * k] * b[j];
                for (size_t t = 1; t < k; ++t)
                    dot = dot + a[i * k + t] * b[t * n + j];
                reference[i * n + j] = dot;
            }
        auto* dst = output.data() + 1;
        auto compare = [&] {
            check(!std::memcmp(reference.data(), dst, m * n * sizeof(T)), "product shape, sign or rounding");
            check(output.front() == T(71) && output.back() == T(71), "panel store past output");
            std::fill_n(dst, m * n, T(-71));
        };
        check(hap::loops::panels<false, false>(code, a.data(), b.data(), dst, m, k, n), "scratch");
        compare();
        check(hap::loops::panels<true, false>(code, a.data(), bt.data(), dst, m, k, n), "transpose scratch");
        compare();
        hap::loops::matrix(code, a.data(), b.data(), dst, m, k, n);
        compare();
        hap::loops::cross<false>(code, a.data(), bt.data(), dst, m, k, n);
        compare();
        hap::loops::column_gram(code, at.data(), g.data(), m, k);
        for (size_t i = 0; i < m; ++i)
            for (size_t j = 0; j < m; ++j) {
                T dot = a[i * k] * a[j * k];
                for (size_t t = 1; t < k; ++t)
                    dot = dot + a[i * k + t] * a[j * k + t];
                check(!std::memcmp(&g[i * m + j], &dot, sizeof(T)), "column Gram order");
            }
    }
}

inline int run() {
    partitions();
    maps();
    trees<float>(hapanta_PairDot, hapanta_DeviationsTree);
    trees<double>(hapanta_PairDotD, hapanta_DeviationsTreeD);
    if (hap::work::capacity() == 1) {
        cache_boundary<float>(hapanta_PairDot);
        cache_boundary<double>(hapanta_PairDotD);
    }
    faults();
    matrix();
    gram<float>(hapanta_Matrix);
    gram<double>(hapanta_MatrixD);
    products<float>(hapanta_Matrix);
    products<double>(hapanta_MatrixD);
    std::cout << "Parallel output, rounding and fault order passed, worker limit=" << hap::work::capacity()
              << '\n';
    return 0;
}
} // namespace parallel_test

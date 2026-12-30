#include "../../native/guard.hpp"
#include <hapanta/native.hpp>

#include <array>
#include <cmath>
#include <iostream>

extern "C" {
hapanta_f32_map hapanta_Length;
hapanta_f64_map hapanta_Delta;
hapanta_f64_map hapanta_Shift;
hapanta_i32_map hapanta_Add;
hapanta_f32_map hapanta_Triple;
hapanta_f64_map hapanta_Wide;
}

namespace {
template <class T, class Map> void check_windows(Map kernel, size_t width, Guard& input, Guard& output) {
    // Every result touches its own right halo. A count smaller than the
    // window must leave the entire output page untouched.
    for (size_t n = 0; n <= 135; ++n) {
        const auto count = n >= width ? n - width + 1 : 0;
        auto x = input.end<T>(n);
        auto y = output.end<T>(count);
        for (size_t i = 0; i < n; ++i)
            x[i] = i % 7 == 0 ? T(1e20) : i % 7 == 2 ? T(-1e20) : T(i + 1);
        y[-1] = T(123);
        kernel(nullptr, x, y, n);
        if (y[-1] != T(123))
            throw std::runtime_error("moving sum underwrote output");
        for (size_t i = 0; i < count; ++i) {
            T expected = x[i];
            for (size_t j = 1; j < width; ++j)
                expected += x[i + j];
            if (y[i] != expected)
                throw std::runtime_error("incorrect ordered moving sum");
        }
    }
}

void exercise_maps() {
    Guard left, right, out;
    check_windows<float>(hapanta_Triple, 3, right, out);
    check_windows<double>(hapanta_Wide, 64, right, out);
    // With no readable padding, a final over-wide load or store is a fault.
    // Triples give exact results so that the comparison is independent of libm.
    for (size_t n = 0; n <= 97; ++n) {
        auto x = left.end<float>(n);
        auto y = right.end<float>(n);
        auto lengths = out.end<float>(n);
        for (size_t i = 0; i < n; ++i) {
            x[i] = -3 * static_cast<float>(i + 1);
            y[i] = 4 * static_cast<float>(i + 1);
        }
        hapanta_Length(x, y, lengths, n);
        for (size_t i = 0; i < n; ++i)
            if (lengths[i] != 5 * static_cast<float>(i + 1))
                throw std::runtime_error("incorrect f32 length");

        auto a = left.end<double>(n);
        auto b = right.end<double>(n);
        auto result = out.end<double>(n);
        for (size_t i = 0; i < n; ++i) {
            a[i] = static_cast<double>(i) - 42;
            b[i] = static_cast<double>(i * 3) - 127;
        }
        hapanta_Delta(a, b, result, n);
        for (size_t i = 0; i < n; ++i)
            if (result[i] != (a[i] - std::abs(b[i])) / 2)
                throw std::runtime_error("incorrect f64 delta");

        auto bias = left.end<double>(1);
        *bias = 0.125;
        hapanta_Shift(bias, b, result, n);
        for (size_t i = 0; i < n; ++i)
            if (result[i] != 0.125 - b[i])
                throw std::runtime_error("incorrect scalar broadcast");

        auto p = left.end<int32_t>(n);
        auto q = right.end<int32_t>(n);
        auto sums = out.end<int32_t>(n);
        for (size_t i = 0; i < n; ++i) {
            p[i] = static_cast<int32_t>(i);
            q[i] = 1;
        }
        if (hapanta_Add(p, q, sums, n))
            throw std::runtime_error("spurious i32 fault");
        for (size_t i = 0; i < n; ++i)
            if (sums[i] != static_cast<int32_t>(i + 1))
                throw std::runtime_error("incorrect i32 sum");
        // Leave later failures in place to check that the first fault wins.
        for (size_t i = n; i != 0; --i) {
            p[i - 1] = INT32_MAX;
            const auto code = hapanta_Add(p, q, sums, n);
            if (!(code & 0xffff) || (code >> 16) != i - 1)
                throw std::runtime_error("incorrect first i32 fault");
        }
    }
}
} // namespace

int main() try {
    const auto previous = hap::native::detail::fp_control();
    {
        hap::native::Context context;
        exercise_maps();
        std::array<float, 3> x{3, 5, 8}, y{4, 12, 15}, length{};
        hapanta_Length(x.data(), y.data(), length.data(), length.size());
        if (length != std::array<float, 3>{5, 13, 17})
            return 1;
        for (auto v : length)
            std::cout << v << '\n';

        std::array<int32_t, 3> a{1, INT32_MAX, 3}, b{2, 1, 1}, sums{};
        const auto status = hapanta_Add(a.data(), b.data(), sums.data(), sums.size());
        if (!status || (status >> 16) != 1)
            return 1;
        std::cout << "Overflow at index " << (status >> 16) << '\n';
    }
    return previous == hap::native::detail::fp_control() ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

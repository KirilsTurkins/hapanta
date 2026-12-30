#include "array/array.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <type_traits>
#include <iostream>
#include <random>

using namespace hap;
using namespace hap::rt;
using R = Reduction;
using M = Math;
namespace {
std::mt19937_64 random_bits(781392);
size_t comparisons = 0;
template <class T> void compare(T x, T y) {
    ++comparisons;
    if (std::memcmp(&x, &y, sizeof(T)) == 0)
        return;
    if constexpr (std::is_floating_point_v<T>)
        if (std::isnan(x) && std::isnan(y))
            return;
    throw std::runtime_error("reduction mismatch at comparison " + std::to_string(comparisons));
}

template <class T> T operation(M op, T x, T y) {
    if (op == M::add)
        return x + y;
    if (op == M::sub)
        return x - y;
    if (op == M::mul)
        return x * y;
    if constexpr (std::is_floating_point_v<T>) {
        if (std::isnan(x) || std::isnan(y))
            return std::numeric_limits<T>::quiet_NaN();
        if (x == y && x == 0) {
            if (op == M::min)
                return std::signbit(x) ? x : y;
            return std::signbit(x) ? y : x;
        }
    }
    return op == M::min ? std::min(x, y) : std::max(x, y);
}

template <class T, Kind K> void exercise(size_t n, size_t width) {
    const Shape shape{{"batch", 2, {}}, {"row", n, {}}, {"col", width, {}}};
    const Shape smaller{{"batch", 2, {}}, {"col", width, {}}};
    std::vector<T> input(2 * n * width);
    for (auto& x : input) {
        if constexpr (std::is_floating_point_v<T>) {
            using U = std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t>;
            x = std::bit_cast<T>(static_cast<U>(random_bits()));
        } else
            x = static_cast<T>(random_bits() % 3) - 1;
    }
    const auto source = stored(K, input, shape);
    const auto seed = stored(K, std::vector<T>{T(-1)});
    for (auto op : {M::add, M::sub, M::mul, M::min, M::max})
        for (auto how : {R::fold, R::scan, R::tree})
            for (bool start : {false, true}) {
                if (start && how == R::tree)
                    continue;
                if (!n && !start && how != R::scan && op != M::add && op != M::mul)
                    continue;
                auto out = reduce(how, op, start ? &seed : nullptr, source, "row", "oracle");
                if (out.shape != (how == R::scan ? shape : smaller))
                    throw std::runtime_error("reduction shape");
                const auto& data = out.template get<std::vector<T>>();
                const auto flipped = reduce(how, op, start ? &seed : nullptr, source, "row", "oracle", true);
                if (flipped.shape != Shape(out.shape.rbegin(), out.shape.rend()))
                    throw std::runtime_error("transpose reduction shape");
                const auto& transposed = flipped.template get<std::vector<T>>();
                for (size_t batch = 0; batch < 2; ++batch)
                    for (size_t col = 0; col < width; ++col) {
                        auto lane = batch * width + col;
                        T expected = start ? T(-1) : T(op == M::mul);
                        std::vector<T> round;
                        for (size_t row = 0; row < n; ++row) {
                            size_t p = (batch * n + row) * width + col;
                            if (how == R::tree)
                                round.push_back(input[p]);
                            else {
                                expected = !start && !row ? input[p] : operation(op, expected, input[p]);
                                if (how == R::scan) {
                                    compare(data[p], expected);
                                    compare(transposed[(col * n + row) * 2 + batch], expected);
                                }
                            }
                        }
                        if (how == R::tree && n) {
                            while (round.size() > 1) {
                                std::vector<T> next;
                                for (size_t i = 0; i < round.size(); i += 2)
                                    next.push_back(i + 1 == round.size()
                                                       ? round[i]
                                                       : operation(op, round[i], round[i + 1]));
                                round.swap(next);
                            }
                            expected = round.front();
                        }
                        if (how != R::scan) {
                            compare(data[lane], expected);
                            compare(transposed[col * 2 + batch], expected);
                        }
                    }
            }
}
} // namespace
int main() try {
    for (auto w : {1u, 3u, 9u})
        for (size_t n = 0; n <= 130; ++n) {
            exercise<int32_t, Kind::i32>(n, w);
            exercise<float, Kind::f32>(n, w);
            exercise<double, Kind::f64>(n, w);
        }
    std::cout << comparisons
              << " independent checks for folds, scans, seeds, transpose and tree order passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

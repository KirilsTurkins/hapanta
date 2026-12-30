#include "array/array.hpp"

#include <bit>
#include <cstring>
#include <iostream>
#include <random>

using namespace hap;
using namespace hap::rt;
using M = Math;
namespace {
std::mt19937 rng(91452);
size_t comparisons{}, errors{};
void require(bool ok) {
    ++comparisons;
    if (!ok)
        throw std::runtime_error("window mismatch at " + std::to_string(comparisons));
}

void checked(const Ints& x, size_t width) {
    size_t i = 0, j = 0;
    Ints expected;
    for (; i + width <= x.size(); ++i) {
        int64_t total = 0;
        for (j = 0; j < width; ++j) {
            total += x[i + j];
            if (total < INT32_MIN || total > INT32_MAX)
                break;
        }
        if (j != width)
            break;
        expected.push_back(static_cast<int32_t>(total));
    }
    const auto source = stored(Kind::i32, x, vector_shape(x.size()));
    const bool fails = i + width <= x.size();
    try {
        const auto actual = sliding(M::add, source, width, "check");
        require(!fails && actual.get<Ints>() == expected);
    } catch (const Fault& e) {
        const auto msg =
            "check: i32 overflow at index " + std::to_string(i) + ", element " + std::to_string(j);
        require(fails && e.what() == msg);
        ++errors;
    }
    require(arena.current_index == unknown);
}
template <class T> void compare(T x, T y) {
    if constexpr (std::is_floating_point_v<T>) {
        if (std::isnan(x) && std::isnan(y)) {
            require(true);
            return;
        }
    }
    require(!std::memcmp(&x, &y, sizeof(T)));
}

template <class T, Kind K> void test(size_t n) {
    std::vector<T> input(n);
    for (size_t i = 0; i < n; ++i) {
        if constexpr (std::is_floating_point_v<T>) {
            using U = std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t>;
            input[i] = std::bit_cast<T>(static_cast<U>((uint64_t(rng()) << 32) | rng()));
            if (i % 37 == 0)
                input[i] = std::numeric_limits<T>::quiet_NaN();
            if (i % 13 == 0 || i % 13 == 1)
                input[i] = i % 2 ? T(0) : -T(0);
        } else
            input[i] = static_cast<T>(rng() % 61) - 30;
    }
    const auto source = stored(K, input, vector_shape(n));
    for (size_t w = 1; w <= n + 1; ++w) {
        const size_t count = n + 1 - w;
        for (auto op : {M::add, M::min, M::max}) {
            const auto v = sliding(op, source, w, "oracle");
            require(v.shape == vector_shape(count));
            const auto& output = v.template get<std::vector<T>>();
            for (size_t i = 0; i < count; ++i) {
                T value = input[i];
                for (size_t j = 1; j < w; ++j) {
                    const T next = input[i + j];
                    if (op == M::add)
                        value += next;
                    else if constexpr (std::is_floating_point_v<T>) {
                        if (std::isnan(next) || std::isnan(value))
                            value = std::numeric_limits<T>::quiet_NaN();
                        else if (value == 0 && next == 0) {
                            if (std::signbit(next) == (op == M::min))
                                value = next;
                        } else
                            value = op == M::min ? std::min(value, next) : std::max(value, next);
                    } else
                        value = op == M::min ? std::min(value, next) : std::max(value, next);
                }
                compare(value, output[i]);
            }
        }
        if constexpr (std::is_integral_v<T>) {
            Flags flags;
            for (auto x : input)
                flags.push_back(static_cast<uint8_t>(x < 0));
            const auto mask = stored(Kind::flag, flags, vector_shape(n));
            for (auto op : {M::land, M::lor, M::lxor}) {
                const auto actual = sliding(op, mask, w, "flags");
                for (size_t i = 0; i < count; ++i) {
                    size_t ones = 0;
                    for (size_t j = 0; j < w; ++j)
                        ones += flags[i + j];
                    const auto value = op == M::land ? ones == w : op == M::lor ? ones != 0 : (ones & 1) != 0;
                    require(actual.template get<Flags>()[i] == static_cast<uint8_t>(value));
                }
            }
        }
    }
}
} // namespace
int main() try {
    for (size_t n = 0; n <= 130; ++n) {
        test<int32_t, Kind::i32>(n);
        test<float, Kind::f32>(n);
        test<double, Kind::f64>(n);
        Ints x(n);
        for (size_t j = 0; j < n; ++j)
            x[j] = j % 2 ? INT32_MAX : -INT32_MAX;
        for (size_t w = 1; w <= n + 1; ++w)
            checked(x, w);
        for (auto& v : x)
            v = std::bit_cast<int32_t>(static_cast<uint32_t>(rng()));
        for (size_t w = 1; w <= n + 1; ++w)
            checked(x, w);
    }
    // A canceled failure in each possible window, after a long safe prefix.
    for (size_t k = 1; k <= 513; ++k) {
        Ints x(k, -1);
        x.insert(x.end(), {INT32_MAX, 1, -1});
        checked(x, 3);
        Ints y(k, 1);
        y.insert(y.end(), {INT32_MIN, -1, 1});
        checked(y, 3);
    }
    std::cout << comparisons << " independent window checks, " << errors << " checked failures passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

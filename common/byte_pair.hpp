#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace hap::standard {
// A pure provider may offer a second entry for two borrowed positional
// byte vectors. It must consume both views before returning and either
// answer a predicate or fill the caller's entire fixed-size destination.
struct BytePair {
    using Test = bool (*)(std::string_view, std::string_view);
    using Write = void (*)(std::string_view, std::string_view, uint8_t*);
    Test test;
    Write write;
    size_t width;

    constexpr explicit BytePair(Test function) : test(function), write(nullptr), width(0) {}
    template <size_t N, void (*Emit)(std::string_view, std::string_view, std::span<uint8_t, N>)>
    static constexpr BytePair output() {
        static_assert(N > 0 && N != std::dynamic_extent);
        return BytePair([](std::string_view a, std::string_view b,
                           uint8_t* out) { Emit(a, b, std::span<uint8_t, N>(out, N)); },
                        N);
    }

  private:
    constexpr BytePair(Write function, size_t size) : test(nullptr), write(function), width(size) {}
};

// Each descriptor is an independent symbol. Only programs calling
// the corresponding standard member need to link the provider.
constexpr bool byte_pair(std::string_view target) {
    return target == "hp_std_crypto_Mac" || target == "hp_std_crypto_FixedEqual";
}
} // namespace hap::standard

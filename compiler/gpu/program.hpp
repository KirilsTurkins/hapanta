#pragma once

#include "common/device/image.hpp"
#include "common/device/inputs.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace hap::gpu {
// A closed scalar expression for one lane. No driver handles, addresses
// or unchecked text ever cross the language boundary. Inputs 0 and 1
// are the right and left arguments of an equation. A region can bind
// additional inputs in first-read order. Each step defines a new value.
using device::Lane;
using Value = uint8_t;
inline constexpr Value right_input = 0, left_input = 1, first_result = device::max_inputs, constant = 255;
inline constexpr size_t max_steps = 32;
enum class Op : uint8_t {
    bit_and,
    bit_or,
    bit_xor,
    permute,
    add,
    reverse_subtract,
    multiply,
    minimum,
    maximum,
    absolute,
    fadd,
    fmul,
    freverse_subtract
};
struct Step {
    Op op;
    Value source;
    Value other = constant;
    uint32_t immediate = 0;
    bool operator==(const Step&) const = default;
};
struct Map {
    Lane lane;
    std::vector<Step> steps;
    uint8_t arity = 1;
    bool operator==(const Map&) const = default;
};
struct Kernel {
    std::string symbol;
    std::vector<Map> variants;
};
// Shared by expression recognition, the IR verifier and native emission.
bool valid(const Map&) noexcept;
bool valid(std::span<const Map>) noexcept;
constexpr bool signed_lane(Lane lane) {
    return lane == Lane::integer || lane == Lane::i32;
}
constexpr std::string_view kind(Lane lane) {
    switch (lane) {
    case Lane::byte:
    case Lane::rgba:
        return "u8";
    case Lane::word:
        return "u32";
    case Lane::real:
        return "f32";
    case Lane::i32:
        return "i32";
    case Lane::integer:
        return "ℤ";
    }
    return {};
}
// Every intermediate must fit the lane for every admitted input.
// A disengaged result means that the graph has no useful domain.
std::optional<uint32_t> input_limit(const Map&) noexcept;
// Native emission may substitute an equivalent, cheaper expression.
// The domain guard always comes from the original verified graph.
Map simplify(const Map&);
} // namespace hap::gpu

#pragma once

#include <cstddef>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hap {
inline constexpr size_t unknown = std::numeric_limits<size_t>::max();
struct Axis {
    std::string name;
    size_t length = unknown;
    std::string variable;
    bool operator==(const Axis&) const = default;
};
using Shape = std::vector<Axis>;
// The common case has no named dimension variables. Allocate a
// constraint map only on the first variable binding.
using Constraints = std::optional<std::map<std::string, size_t>>;
inline bool named(const Shape& s) {
    return !s.empty() && !s.front().name.empty();
}
std::string describe(const Shape&);
size_t volume(const Shape&);
size_t axis_index(const Shape&, std::string_view);
void validate(const Shape&);
Shape contraction(const Shape& left, const Shape& right);
void check_agreement(const Shape&, const Shape&);
Shape agree(const Shape&, const Shape&);
Shape append(Shape, const Shape&);
std::vector<size_t> strides(const Shape&);
std::vector<size_t> project(const Shape& source, const Shape& frame);
size_t offset(size_t i, const Shape& frame, const std::vector<size_t>& strides);
void constrain(const Axis& actual, const Axis& pattern, Constraints&);
} // namespace hap

#pragma once

#include "core/algorithm.hpp"
#include "core/math.hpp"

#include <span>

namespace hap::rt {
enum class Reduction { fold, tree, scan };
Kind reduction_kind(Math op, P seed, const V& b);
V reduce(Reduction, Math, P seed, const V& data, std::string_view axis, Site site, bool transposed = false);
Integer integer_dot(const Numbers&, const Numbers&, size_t x, size_t y, size_t dx, size_t dy, size_t length);
V contract(const V& a, const V& b, Site site, Matrix kernel = nullptr);
struct Positions {
    Shape shape;
    std::vector<size_t> positions;
};
void mask_axis(const Shape& key, const Axis& dim);
Positions positions(const V& array, const V& selector, std::string_view axis);
std::pair<size_t, size_t> slice_bounds(const V& amount, size_t length, bool take);
V gather_axis(const V&, Shape shape, size_t axis, std::span<const size_t> indices);
V gather_progression(const V&, Shape shape, size_t axis, size_t start, size_t step);
V slice(const V&, size_t axis, size_t lo, size_t hi, bool reverse = false);
Shape repeat_shape(const V& counts, const V& x);
V repeat(const V& counts, const V& x);
V rotate(const V&, size_t shift);
V transpose(const V&);
V concatenate(const V&, const V&, const Shape&, size_t outer);
V select(const V& array, const V& selector, std::string_view axis = {});
V range(size_t start, size_t stop);
V ravel(const V& data);
V box(V item);
V open(const V&);
V outer(const V& f, const V& a, const V& b, Site site);
V apply_view(const V& path, const V& root);
size_t window_count(const V& data, size_t width);
V sliding(Math op, const V& data, size_t width, Site site, P fallback = nullptr);
V window(const V& f, const V& data, size_t width, Site site);
V grouped(const V& f, const V& keys, const V& values, Site site);
} // namespace hap::rt

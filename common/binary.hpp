#pragma once

#include "common/shape.hpp"

#include <algorithm>

namespace hap {
inline size_t binary_width(std::string_view type) {
    if (type == "u8" || type == "i8")
        return 1;
    if (type == "u16" || type == "i16")
        return 2;
    if (type == "u32" || type == "i32" || type == "f32")
        return 4;
    if (type == "u64" || type == "i64" || type == "f64")
        return 8;
    return 0;
}

// A final byte axis never renames any part of the original frame.
inline Shape byte_shape(Shape shape, size_t width) {
    Axis bytes{"", width, {}};
    if (named(shape)) {
        bytes.name = "byte";
        for (size_t i = 1;
             std::any_of(shape.begin(), shape.end(), [&](const Axis& a) { return a.name == bytes.name; });
             ++i)
            bytes.name = "byte" + std::to_string(i);
    }
    shape.push_back(std::move(bytes));
    validate(shape);
    return shape;
}
} // namespace hap

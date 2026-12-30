#pragma once

#include "core/value.hpp"

namespace hap::rt {
// A source is either constant across the innermost axis or contiguous.
// Only proper subframes need strides or division to recover coordinates.
struct Projection {
    bool scalar, whole, fixed;
    std::vector<size_t> stride;
    Projection(P value, const Shape& frame)
        : scalar(!value || value->scalar()), whole(!scalar && value->shape == frame),
          fixed(scalar || value->shape.back().name != frame.back().name) {
        if (!scalar && !whole)
            stride = project(value->shape, frame);
    }
    bool continues(size_t axis, size_t span) const {
        return whole || scalar || stride[axis] == (fixed ? 0u : span);
    }
    size_t index(size_t i, const Shape& frame) const {
        return whole ? i : scalar ? 0 : offset(i, frame, stride);
    }
};
inline size_t common_span(const Shape& frame, const Projection& a, const Projection& b) {
    size_t span = 1;
    for (size_t j = frame.size(); j-- > 0;) {
        if (frame[j].length == 1)
            continue;
        if (!a.continues(j, span) || !b.continues(j, span))
            break;
        span *= frame[j].length;
    }
    return span;
}
} // namespace hap::rt

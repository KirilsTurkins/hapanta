#pragma once

#include "array/array.hpp"

namespace hap::rt {
// A private repeat plan stores either the original vector and counts,
// or the ordinary materialized result for unsupported inputs.
struct Repeated final : Opaque {
    V source, counts;
    Shape shape;
    bool compressed() const {
        return bool(counts.payload);
    }
    V expand() const {
        return compressed() ? repeat(counts, source) : source;
    }
};
inline const Repeated& repeated(P p) {
    return static_cast<const Repeated&>(*p->get<Resource>());
}
} // namespace hap::rt

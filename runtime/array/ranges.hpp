#pragma once

#include "array/index.hpp"
#include "core/slice.hpp"

namespace hap::rt::patterns {
// Select an accessor once per column. The common u32 and u64 layouts
// stay in their producer's buffer throughout validation and iteration.
class Endpoints {
    const void* values = nullptr;
    int64_t (*read)(const void*, size_t) = nullptr;

  public:
    void bind(const V& data) {
        values = input_data(data);
        if (data.kind == Kind::integer) {
            read = [](const void* p, size_t i) { return static_cast<const Exact*>(p)[i].n.signed64(); };
            return;
        }
        with_fixed(data.kind, [&]<class T> {
            read = [](const void* p, size_t i) { return ordinal_number(static_cast<const T*>(p)[i]); };
        });
    }
    int64_t operator[](size_t i) const {
        return read(values, i);
    }
};

// A pair of position vectors describes independent half-open ranges.
// Overlap, repeated and out-of-order ranges are intentional. Check all
// bounds in row order before any consumer can fault on an earlier piece.
class Ranges {
    Endpoints starts, stops;
    size_t length = unknown;
    size_t extent = unknown;
    bool abstract = false;

    std::pair<size_t, size_t> at(size_t i) const {
        auto lo = normalize_index(starts[i], extent, true);
        auto hi = normalize_index(stops[i], extent, true);
        if (lo > hi)
            throw std::invalid_argument("slice bounds out of order");
        return {lo, hi};
    }

  public:
    Ranges(const V& start, const V& stop, const V& data)
        : length(start.size()), extent(data.size()), abstract(start.form || stop.form || data.form) {
        for (auto p : {&start, &stop})
            if (p->shape.size() != 1 || named(p->shape) || !index_kind(p->kind))
                throw std::invalid_argument("start and stop must be positional integer vectors");
        if (length == unknown)
            length = stop.size();
        if (stop.size() != unknown && length != stop.size())
            throw std::invalid_argument("start and stop must have equal lengths");
        if (abstract)
            return;
        starts.bind(start);
        stops.bind(stop);
        for (size_t i = 0; i < length; ++i)
            (void)at(i);
    }
    bool form() const {
        return abstract;
    }
    size_t count() const {
        return length;
    }
    template <class Emit> void parts(Emit emit) const {
        for (size_t i = 0; i < length; ++i) {
            const auto [lo, hi] = at(i);
            emit(lo, hi);
        }
    }
};
} // namespace hap::rt::patterns

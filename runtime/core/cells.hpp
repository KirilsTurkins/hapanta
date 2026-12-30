#pragma once

#include "core/algorithm.hpp"

namespace hap::rt {
struct Partition {
    P input;
    Shape frame, cell;
    std::vector<size_t> frame_strides, cell_strides;
    bool whole{}, descriptor{};
    Partition(P x, const V& pattern);
    V prototype() const;
    V part(size_t frame_index) const;
};
struct CellResults {
    V out, element;
    size_t cursor = 0;
    void append_cell(size_t i, const Shape& frame, const V& answer);
    void append_literal(size_t i, const Shape& frame, const V& answer, size_t count);
};
V lift(const Partition& left, const Partition& right, const Operation& operation, Site site,
       P result_form = nullptr);
} // namespace hap::rt

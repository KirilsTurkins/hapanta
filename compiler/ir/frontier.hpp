#pragma once
#include "ir/input.hpp"

namespace hap::ir {
// Unit insertion/deletion with unit mismatch cost. The column count
// may be the length of the pattern or a separately checked value.
struct Frontier {
    static constexpr auto entry = "hp_try_frontier";
    Input rows, columns, extent;
    bool valid() const {
        return rows.valid() && columns.valid() && (extent.valid() || extent == Input{});
    }
    bool dyad() const {
        return rows.base == 2 || columns.base == 2 || extent.base == 2;
    }
    std::string metadata() const {
        return rows.encode() + columns.encode() + extent.encode();
    }
    uint64_t layout() const {
        return extent.valid();
    }
};
} // namespace hap::ir

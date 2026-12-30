#pragma once
#include "ir/input.hpp"
#include "common/statistics.hpp"
#include <vector>

namespace hap::ir {
enum class ElementOp {
    read,
    constant,
    fixed,
    previous,
    add,
    sub,
    mul,
    abs,
    minimum,
    maximum,
    equal,
    greater,
    both,
    either,
    inverse,
    masked
};
struct CellOp {
    ElementOp op;
    unsigned a = 0, b = 0;
    int32_t value = 0;
    bool operator==(const CellOp&) const = default;
};
struct Statistic {
    unsigned cell;
    bool count;
    bool operator==(const Statistic&) const = default;
};
struct ScalarFormula {
    enum class Op { value, parameter, literal, add, sub, mul };
    Op op;
    unsigned a = 0, b = 0;
    int32_t value = 0;
    bool operator==(const ScalarFormula&) const = default;
};
struct Projection {
    Input source;
    unsigned index;
    bool operator==(const Projection&) const = default;
};

// Every read of a plane uses the same output domain. A distinct plane
// can name a different source or a different row in the same source.
struct Statistics {
    static constexpr auto entry = "hp_try_statistics";
    StatisticsShape shape;
    std::vector<Projection> planes, constants;
    Input parameter;
    std::vector<CellOp> cells;
    std::vector<Statistic> totals;
    std::vector<ScalarFormula> answer;
    uint32_t limit() const;
    bool valid() const;
    bool dyad() const;
    uint64_t layout() const;
    std::string metadata() const;
};
} // namespace hap::ir

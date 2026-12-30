#pragma once

#include "transform/kernel.hpp"

namespace hap::transform {
using Records = std::map<const Stmt*, ir::RecordOp>;

// Only resolved, single-equation verbs with the proven input record form
// participate. Names of the fields and algorithms are unrestricted.
std::optional<ir::RecordOp> record_operation(const Stmt& fn, const std::optional<ir::PairFields>& right,
                                             const std::optional<Shape>& cell, const Resolutions& resolutions,
                                             const Records& records);
std::optional<std::string> record_columns(const Stmt&, const ir::Function&);
using NumericFields = std::map<std::string, std::string, std::less<>>;
struct ColumnPattern {
    std::string_view scalar;
    const NumericFields* fields;
};
struct Formula {
    ir::Kernel kernel;
    std::string columns;
};
std::optional<Formula> column_formula(const ir::Function& fn, ColumnPattern left, ColumnPattern right);
void fold_records(ir::Program&);
} // namespace hap::transform

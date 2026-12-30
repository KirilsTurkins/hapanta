#pragma once

#include "common/shape.hpp"
#include "hir/terms.hpp"

#include <optional>

namespace hap::transform {
struct ArrayLiteral {
    std::string type;
    Shape shape;
    std::string bytes;
};
std::string array_literal_header(const Shape& shape);
std::optional<ArrayLiteral> literal_array(const E&);
} // namespace hap::transform

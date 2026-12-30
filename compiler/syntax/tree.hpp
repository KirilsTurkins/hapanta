#pragma once

#include "hir/terms.hpp"
#include "syntax/source.hpp"

namespace hap {
E expression(std::span<const Token> tokens);
Block parse(const Source& source);
Block parse_for_analysis(const Source& source, AnalysisScan& scan);
} // namespace hap

#pragma once

#include "hir/location.hpp"

#include <memory>
#include <span>
#include <vector>

namespace hap {
// Reader, binder and equation recognizers share the language operators.
// Token streams and source storage stay with the reader.
enum class Syntax {
    number,
    text,
    bytes,
    character,
    name,
    primitive,
    call,
    strand,
    stack,
    record,
    computed_record,
    named_item,
    dynamic_field,
    field,
    bracket,
    label,
    range,
    lambda,
    modifier,
    fork,
    focus,
    wildcard,
    residual,
    form_parameter
};
struct Expr;
// Published nodes are immutable. Graphs own their operands.
using E = std::shared_ptr<const Expr>;
struct Expr {
    Syntax kind;
    Span at;
    std::string text;
    bool verb = false;
    std::vector<E> args;
    std::vector<std::string> labels;
    bool gpu = false;
};

enum class Statement { definition, equation, test, law, guard, bind_tag, result };
struct Stmt {
    Statement kind{};
    Span at;
    std::string name;
    Span name_at;
    bool shared = false;
    bool effect = false;
    E left, right, value;
    std::vector<Stmt> body;
    Position value_at, end;
    bool gpu = false;
};

using Block = std::vector<Stmt>;
std::string render(const E& expr);
// Runtime fault sites include an expression only for a developer graph.
// A released application reports its stable site ID to the private map.
std::string fault_site(const E& expr);
// Returns an empty string for a computed receiver or an unrooted field.
std::string qualified_name(const E& expr);
} // namespace hap

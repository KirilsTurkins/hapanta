#pragma once

#include "x64/generate.hpp"
#include "common/byte_reduction.hpp"
#include <span>

#include <array>
#include <compare>
#include <map>
#include <variant>

namespace hap::x64::value_code {
// Accept x when uint8_t((x & keep) - first) < length.
// A class describes a predicate, never input data or its results.
struct ByteClass {
    uint8_t keep, first, length;
    auto operator<=>(const ByteClass&) const = default;
};

// Bit x gives the answer for byte x. A range is preferable when
// possible, but the complete bitmap costs only 32 bytes.
using ByteBitmap = std::array<uint8_t, 32>;
struct ByteFilter {
    std::variant<ByteClass, ByteBitmap> pattern;
    auto operator<=>(const ByteFilter&) const = default;
};

struct Step;
class ByteClasses {
    using Source = std::variant<ir::Predicate, ByteFilter>;
    std::map<std::pair<Source, ByteReduction::Mode>, std::string> reductions;
    struct Symbols {
        std::string masks, dense;
    };
    std::map<ByteFilter, Symbols> symbols;
    void emit_reductions(obj::Image&, Target, Report&) const;
    size_t serial = 0;
    std::map<std::string_view, const ir::ByteMap*, std::less<>> mappings;

  public:
    explicit ByteClasses(const ir::Program& program);
    const ir::ByteMap* mapping(std::string_view body, ByteMode mode) const;
    const ByteFilter* remember(ByteFilter filter);
    const std::string& intern(const ByteFilter& filter, bool dense = false);
    struct Spans {
        unsigned reductions = 0, positions = 0;
    };
    Spans bind_spans(std::span<Step>, Target);
    void emit(obj::Image&, Target, Report&) const;
};
} // namespace hap::x64::value_code

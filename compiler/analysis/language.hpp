#pragma once

#include <span>
#include <string_view>

namespace hap::analysis {
// Ordinals are part of source report schema 1. Append new roles at the end.
enum class TokenRole : unsigned {
    variable,
    function,
    keyword,
    comment,
    string,
    number,
    operation,
    parameter,
    type,
    module,
    property
};
enum Modifier : unsigned { declaration = 1, readonly = 2, default_library = 4 };
struct Glyph {
    std::string_view spelling, reading, example, unicode;
};
struct Classification {
    TokenRole lexical;
    TokenRole semantic;
    unsigned modifiers;
    const Glyph* glyph;
    // Offset of the first glyph within this token. Only byte literals
    // have a prefix before the opening quote. Both quotes are selectable.
    unsigned glyph_offset{};
    bool glyph_at_end{};
};
std::span<const Glyph> glyphs();
std::span<const std::string_view> token_roles();
std::span<const std::string_view> token_modifiers();
} // namespace hap::analysis

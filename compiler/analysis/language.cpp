#include "analysis/document.hpp"
#include "common/literal.hpp"

#include <map>

namespace hap::analysis {
std::span<const Glyph> glyphs() {
    // Readings from Kirils Turkins, Hapanta Glyph index (CC BY 4.0).
    // Illustrative examples are MIT-0. See docs/licensing.md.
    static constexpr Glyph table[]{
#include "glyphs.inc"
    };
    return table;
}
std::span<const std::string_view> token_roles() {
    static constexpr std::string_view names[]{"variable", "function",  "keyword",  "comment",
                                              "string",   "number",    "operator", "parameter",
                                              "type",     "namespace", "property"};
    static_assert(std::size(names) == unsigned(TokenRole::property) + 1);
    return names;
}
std::span<const std::string_view> token_modifiers() {
    static constexpr std::string_view names[]{"declaration", "readonly", "defaultLibrary"};
    return names;
}

namespace {
TokenRole lexical_role(const Token& token) {
    switch (token.kind) {
    case TokenKind::name:
        if (token.text == "true" || token.text == "false")
            return TokenRole::keyword;
        return token.verb() ? TokenRole::function : TokenRole::variable;
    case TokenKind::comment:
        return TokenRole::comment;
    case TokenKind::number:
        return TokenRole::number;
    case TokenKind::glyph:
        return TokenRole::operation;
    default:
        return TokenRole::string;
    }
}
const Glyph* lookup(std::string_view key) {
    static const auto by_spelling = [] {
        std::map<std::string_view, const Glyph*, std::less<>> entries;
        for (const auto& glyph : glyphs()) {
            auto word = glyph.spelling;
            entries.emplace(word, &glyph);
            if (word != "/₂" && scalar_width(word) == 2) {
                // Both delimiters belong to the same entry.
                size_t second = 1;
                while (second < word.size() && (static_cast<unsigned char>(word[second]) & 0xc0) == 0x80)
                    ++second;
                entries.emplace(word.substr(0, second), &glyph);
                entries.emplace(word.substr(second), &glyph);
            }
        }
        return entries;
    }();
    const auto found = by_spelling.find(key);
    return found == by_spelling.end() ? nullptr : found->second;
}
const Glyph* glyph_for(const Line& line, size_t i) {
    const auto& t = line.tokens[i];
    switch (t.kind) {
    case TokenKind::name:
        if (t.text.starts_with("∆"))
            return lookup("∆");
        return t.text == "ℤ" || t.text == "ℚ" ? lookup(t.text) : nullptr;
    case TokenKind::comment:
        return lookup("⍝");
    case TokenKind::character:
        return lookup("'");
    case TokenKind::bytes:
    case TokenKind::text:
        return lookup("\"");
    case TokenKind::number:
        return t.text.starts_with("¯") ? lookup("¯") : nullptr;
    case TokenKind::glyph:
        if (t.is("₂") || (t.is("/") && i + 1 < line.tokens.size() && line.tokens[i + 1].is("₂")))
            return lookup("/₂");
        return lookup(t.text);
    }
    return nullptr;
}
} // namespace

Classification Document::classify(const Line& line, size_t i) const {
    const auto& t = line.tokens.at(i);
    const auto lexical = lexical_role(t);
    Classification role{lexical, lexical, 0, glyph_for(line, i)};
    if (t.kind == TokenKind::bytes || t.kind == TokenKind::character || t.kind == TokenKind::text) {
        role.glyph_offset = t.kind == TokenKind::bytes ? 1u : 0u;
        role.glyph_at_end = true;
    }
    if (t.kind != TokenKind::name)
        return role;
    if (const auto* ref = reference(t.at.line, t.at.column)) {
        const auto& symbol = symbols.at(ref->symbol);
        if (symbol.role == Role::parameter || symbol.role == Role::dimension)
            role.semantic = TokenRole::parameter;
        if (symbol.role == Role::module)
            role.semantic = TokenRole::module;
        if (symbol.role == Role::grant)
            role.semantic = TokenRole::property;
        role.modifiers = (ref->declaration ? Modifier::declaration : 0u) | Modifier::readonly;
    } else if (builtin_form(t.text)) {
        role.semantic = TokenRole::type;
        role.modifiers = Modifier::default_library;
    }
    return role;
}
} // namespace hap::analysis

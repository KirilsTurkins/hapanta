#pragma once

#include "hir/location.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace hap {
struct Source {
    std::string file;
    std::string text;
    static Source read(const std::filesystem::path&);
};

enum class TokenKind { name, glyph, number, text, character, bytes, comment };
struct Token {
    TokenKind kind;
    Span at;
    std::string text;
    unsigned width = 0;
    unsigned utf16_width = 0;
    Position end() const {
        return {at.line, at.column + width, at.utf16_column + utf16_width};
    }
    bool is(std::string_view x) const {
        return (kind == TokenKind::glyph || kind == TokenKind::name) && text == x;
    }
    bool verb() const;
};
struct Line {
    unsigned indent;
    std::vector<Token> tokens;
};

std::vector<Line> lex(const Source& source);
// Inspection consumes the same logical statements as compilation. It also
// keeps physical tokens (including comments) and skips malformed statements.
struct AnalysisScan {
    std::vector<Line> lines;
    std::vector<Diagnostic> errors;
    void report(const Diagnostic& error);
};
std::vector<Line> scan_document(const Source& source, AnalysisScan& scan);
unsigned scalar_width(std::string_view spelling);
unsigned utf16_width(std::string_view spelling);
std::string utf8(const std::filesystem::path& path);
std::filesystem::path path_from_utf8(std::string_view text);
} // namespace hap

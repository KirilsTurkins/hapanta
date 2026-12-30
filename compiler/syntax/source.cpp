#include "syntax/source.hpp"
#include "common/names.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string_view>

namespace hap {
std::string utf8(const std::filesystem::path& path) {
    const auto bytes = path.generic_u8string();
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

std::filesystem::path path_from_utf8(std::string_view text) {
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size()));
}

Source Source::read(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        throw std::runtime_error("cannot open " + utf8(path));
    std::string body{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
    if (in.bad())
        throw std::runtime_error("failed to read " + utf8(path));
    return {utf8(path), std::move(body)};
}

unsigned scalar_width(std::string_view word) {
    return static_cast<unsigned>(
        std::ranges::count_if(word, [](unsigned char c) { return (c & 0xc0) != 0x80; }));
}
unsigned utf16_width(std::string_view word) {
    return scalar_width(word) +
           static_cast<unsigned>(std::ranges::count_if(word, [](unsigned char c) { return c >= 0xf0; }));
}

namespace {
using names::glyphs;
constexpr std::u32string_view open = U"([{⟨⟦";
constexpr std::u32string_view close = U")]}⟩⟧";

using names::digit;
using names::letter;

class Lexer {
    std::string_view rest;
    Span at;
    std::vector<Line> lines;
    std::vector<std::pair<char32_t, Span>> stack;
    Line current{};
    AnalysisScan* capture;
    void emit(Token token) {
        if (capture) {
            auto& physical = capture->lines;
            if (physical.empty() || physical.back().tokens.front().at.line != token.at.line)
                physical.push_back({token.at.column - 1, {}});
            physical.back().tokens.push_back(token);
        }
        if (token.kind != TokenKind::comment)
            current.tokens.push_back(std::move(token));
    }
    void resume_heading(const Span& pos) {
        // A binding arrow cannot occur inside a phrase. An unfinished
        // delimiter must not swallow a fresh heading on the next line.
        if (stack.empty() || stack.front().second.line == pos.line)
            return;
        capture->report(Diagnostic(stack.front().second, "unclosed delimiter"));
        auto first = std::ranges::find_if(current.tokens,
                                          [&](const Token& token) { return token.at.line == pos.line; });
        current.tokens.erase(current.tokens.begin(), first);
        current.indent = (current.tokens.empty() ? pos : current.tokens.front().at).column - 1;
        std::erase_if(stack, [&](const auto& entry) { return entry.second.line != pos.line; });
    }
    char32_t peek() const {
        return scalar(rest, at).cp;
    }
    std::string_view advance() {
        const auto r = scalar(rest, at);
        auto s = rest.substr(0, r.bytes);
        rest.remove_prefix(r.bytes);
        ++at.column;
        at.utf16_column += r.cp > 0xffff ? 2u : 1u;
        return s;
    }
    void finish() {
        if (!current.tokens.empty()) {
            lines.push_back(std::move(current));
            current = {};
        }
    }
    void literal(TokenKind kind, Span pos, char32_t delimiter) {
        advance();
        unsigned length = 0;
        std::string value;
        while (true) {
            if (rest.empty() || peek() == '\r' || peek() == '\n')
                fail(pos, "unterminated literal");
            if (peek() == delimiter) {
                advance();
                if (peek() != delimiter)
                    break;
            }
            if (peek() == '\\') {
                advance();
                switch (peek()) {
                case 'n':
                    value += '\n';
                    break;
                case 't':
                    value += '\t';
                    break;
                case 'r':
                    value += '\r';
                    break;
                case '\\':
                case '"':
                case '\'':
                    value += static_cast<char>(peek());
                    break;
                default:
                    fail(at, "invalid escape sequence");
                }
                advance();
            } else {
                value += advance();
            }
            ++length;
        }
        if (kind == TokenKind::character && length != 1)
            fail(pos, "a character holds one Unicode scalar");
        const auto width = at.column - pos.column;
        const auto utf16_width = at.utf16_column - pos.utf16_column;
        emit({kind, std::move(pos), std::move(value), width, utf16_width});
    }
    void digits() {
        if (!digit(peek()))
            fail(at, "expected a decimal digit");
        while (digit(peek()))
            advance();
    }
    void number() {
        if (peek() == U'¯')
            advance();
        if (rest.starts_with("0x")) {
            advance();
            advance();
            const auto first = rest.size();
            while (digit(peek()) || (peek() >= 'a' && peek() <= 'f') || (peek() >= 'A' && peek() <= 'F'))
                advance();
            if (rest.size() == first)
                fail(at, "expected a hexadecimal digit");
            return;
        }
        digits();
        if (peek() == 'r') {
            advance();
            digits();
            return;
        }
        if (peek() == '.' && rest.size() > 1 && rest[1] >= '0' && rest[1] <= '9') {
            advance();
            digits();
        }
        if (peek() == 'e') {
            advance();
            if (peek() == U'¯')
                advance();
            digits();
        }
        if (peek() == 'u' || peek() == 'i' || peek() == 'f') {
            advance();
            digits();
        }
    }

  public:
    explicit Lexer(const Source& s, AnalysisScan* output = nullptr)
        : rest(s.text), at{s.file}, capture(output) {
        if (rest.starts_with("\xef\xbb\xbf"))
            rest.remove_prefix(3);
    }

    std::vector<Line> scan() {
        while (!rest.empty())
            try {
                const auto c = peek();
                if (c == ' ') {
                    advance();
                    continue;
                }
                if (c == '\t')
                    fail(at, "use spaces for indentation and separation");
                if (c == '\n' || c == '\r') {
                    if (stack.empty())
                        finish();
                    advance();
                    if (c == '\r' && rest.starts_with('\n'))
                        advance();
                    ++at.line;
                    at.column = 1;
                    at.utf16_column = 1;
                    continue;
                }
                if (c == U'⍝') {
                    const auto pos = at;
                    while (!rest.empty() && peek() != '\r' && peek() != '\n')
                        advance();
                    if (capture)
                        emit({TokenKind::comment,
                              pos,
                              {},
                              at.column - pos.column,
                              at.utf16_column - pos.utf16_column});
                    continue;
                }
                if (current.tokens.empty())
                    current.indent = at.column - 1;
                const auto pos = at;
                if (rest.starts_with("b\"")) {
                    advance();
                    literal(TokenKind::bytes, pos, '"');
                    continue;
                }
                if (c == '"' || c == '\'') {
                    literal(c == '"' ? TokenKind::text : TokenKind::character, pos, c);
                    continue;
                }
                const auto start = rest;
                TokenKind kind = TokenKind::glyph;
                if (digit(c) || c == U'¯') {
                    kind = TokenKind::number;
                    number();
                } else if (letter(c)) {
                    kind = TokenKind::name;
                    advance();
                    while (letter(peek()) || digit(peek()))
                        advance();
                } else if (glyphs.find(c) != glyphs.npos) {
                    const auto p = open.find(c);
                    if (capture && (c == U'←' || c == U'⇐' || c == U'↞' || c == U'⊨'))
                        resume_heading(pos);
                    if (p != open.npos) {
                        if (stack.size() >= 128)
                            fail(at, "delimiter nesting exceeds 128");
                        stack.emplace_back(close[p], pos);
                    }
                    if (close.find(c) != close.npos) {
                        if (stack.empty() || stack.back().first != c)
                            fail(pos, "unmatched closing delimiter");
                        stack.pop_back();
                    }
                    advance();
                } else {
                    fail(pos, "unexpected character '" + std::string(advance()) + "'");
                }
                emit({kind, pos, std::string(start.substr(0, start.size() - rest.size())),
                      at.column - pos.column, at.utf16_column - pos.utf16_column});
            } catch (const Diagnostic& error) {
                if (!capture)
                    throw;
                capture->report(error);
                // Keep physical tokens for coloring, discard the invalid statement.
                current = {};
                stack.clear();
                const auto end = rest.find_first_of("\r\n");
                rest.remove_prefix(std::min(end, rest.size()));
            }
        if (!stack.empty()) {
            if (!capture)
                fail(stack.back().second, "unclosed delimiter");
            capture->report(Diagnostic(stack.back().second, "unclosed delimiter"));
            current = {};
        }
        finish();
        return std::move(lines);
    }
};
} // namespace

bool Token::verb() const {
    if (kind != TokenKind::name)
        return false;
    return verb_name(text, at);
}
std::vector<Line> lex(const Source& source) {
    return Lexer(source).scan();
}
void AnalysisScan::report(const Diagnostic& error) {
    // Limit error cascades in a partially written buffer.
    if (errors.size() < 64)
        errors.push_back(error);
}
std::vector<Line> scan_document(const Source& source, AnalysisScan& scan) {
    return Lexer(source, &scan).scan();
}
} // namespace hap

#include "driver/inspection.hpp"
#include "analysis/document.hpp"
#include "artifact/json.hpp"
#include "common/literal.hpp"

#include <map>

namespace hap::driver {
namespace {
using analysis::Role;
using json::Fields;

void position(Fields& row, Position at) {
    row.count("line", at.line - 1);
    row.count("column", at.column - 1);
    row.count("utf16Column", at.utf16_column - 1);
}
void spelling(Fields& row, std::string_view name) {
    row.count("width", scalar_width(name));
    row.count("utf16Width", utf16_width(name));
}
// The binding points at the declaration. Its local spelling can be
// shorter or longer, for example std.dev.frames names devframes.hap.
void occurrence(Fields& row, const analysis::Document& doc, Position at, std::string_view declared) {
    position(row, at);
    const auto* token = doc.token_at(at.line, at.column);
    if (token && token->kind == TokenKind::name) {
        row.count("width", token->width);
        row.count("utf16Width", token->utf16_width);
    } else
        spelling(row, declared);
}
void lexical(Fields& row, const Token& token, const analysis::Classification& role) {
    position(row, token.at.position());
    row.count("width", token.width);
    row.count("utf16Width", token.utf16_width);
    row.text("name", token.kind == TokenKind::name || token.kind == TokenKind::glyph ? token.text : "");
    row.count("kind", unsigned(role.lexical));
    row.count("semanticKind", unsigned(role.semantic));
    row.count("modifiers", role.modifiers);
    row.text("glyph", role.glyph ? role.glyph->spelling : std::string_view{});
    row.count("glyphOffset", role.glyph_offset);
    row.flag("glyphAtEnd", role.glyph_at_end);
}
void glyph(Fields& row, const analysis::Glyph& item) {
    row.text("spelling", item.spelling);
    row.text("reading", item.reading);
    row.text("example", item.example);
    row.text("unicode", item.unicode);
}
void attribution(Fields& body) {
    body.text(
        "glyphSource",
        "Kirils Turkins, Hapanta " HAPANTA_VERSION " Glyph index, docs/specification/30-glyphs.md. "
        "Readings extracted under CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/). Examples MIT-0.");
}
void declaration(Fields& row, const analysis::Symbol& symbol) {
    constexpr std::string_view roles[]{"module", "equation", "value", "parameter", "dimension", "grant"};
    constexpr unsigned kinds[]{2, 12, 13, 13, 13, 8};
    row.text("file", symbol.at.file);
    position(row, symbol.at.position());
    spelling(row, symbol.role == Role::module ? std::string_view{} : std::string_view(symbol.name));
    row.text("name", symbol.name);
    // Keep the original export key separate from local binding identity.
    row.text("key", symbol.shared || symbol.role == Role::grant ? symbol.key : "");
    row.text("binding", symbol.key);
    row.text("signature", symbol.signature);
    row.text("documentation", symbol.documentation);
    row.text("role", roles[size_t(symbol.role)]);
    row.count("kind", kinds[size_t(symbol.role)]);
    row.count("from", symbol.visible_from - 1);
    row.count("until", symbol.visible_until);
    row.count("depth", symbol.depth);
    row.count("startLine", symbol.first.line - 1);
    row.count("startColumn", symbol.first.column - 1);
    row.count("startUtf16", symbol.first.utf16_column - 1);
    row.count("endLine", symbol.end.line - 1);
    row.count("endColumn", symbol.end.column - 1);
    row.count("endUtf16", symbol.end.utf16_column - 1);
    row.flag("shared", symbol.shared);
    row.flag("form", symbol.form);
    row.flag("effect", symbol.effect);
    row.text("type", symbol.type);
    row.flag("knownShape", symbol.shape.has_value());
    row.text("shape", symbol.shape ? describe(*symbol.shape) : "");
}
} // namespace

void write_language(std::ostream& out) {
    out.put('{');
    Fields body(out);
    body.count("schema", 1);
    body.text("version", HAPANTA_VERSION);
    body.list("forms", builtin_forms, quote_json);
    body.list("tokenTypes", analysis::token_roles(), quote_json);
    body.list("tokenModifiers", analysis::token_modifiers(), quote_json);
    body.records("glyphs", analysis::glyphs(), glyph);
    attribution(body);
    out.put('}');
}
void write_analysis(std::ostream& out, const analysis::Document& doc) {
    out.put('{');
    Fields body(out);
    body.count("schema", 1);
    body.text("file", doc.file);
    body.records("diagnostics", doc.diagnostics, [](Fields& row, const analysis::Problem& problem) {
        constexpr std::string_view stages[]{"syntax", "resolution", "checking"};
        row.text("file", problem.at.file);
        position(row, problem.at.position());
        row.count("width", problem.width);
        row.text("stage", stages[size_t(problem.stage)]);
        row.text("message", problem.message);
    });
    std::map<std::string_view, const analysis::Glyph*, std::less<>> used;
    body.records("tokens", [&](auto append) {
        for (const auto& line : doc.lines)
            for (size_t i = 0; i < line.tokens.size(); ++i) {
                const auto role = doc.classify(line, i);
                if (role.glyph)
                    used.emplace(role.glyph->spelling, role.glyph);
                append([&](Fields& row) { lexical(row, line.tokens[i], role); });
            }
    });
    body.records("glyphs", used, [](Fields& row, const auto& item) { glyph(row, *item.second); });
    attribution(body);
    body.records("symbols", doc.symbols, declaration);
    body.records("references", doc.references, [&](Fields& row, const analysis::Reference& ref) {
        const auto& symbol = doc.symbols.at(ref.symbol);
        occurrence(row, doc, ref.at, symbol.name);
        row.text("key", symbol.key);
        row.flag("declaration", ref.declaration);
    });
    body.records("calls", doc.calls, [&](Fields& row, const analysis::Call& call) {
        const auto& callee = doc.symbols.at(call.callee);
        occurrence(row, doc, call.at, callee.name);
        row.text("caller", doc.symbols.at(call.caller).key);
        row.text("callee", callee.key);
        row.count("valence", call.valence);
    });
    body.records("aliases", doc.aliases, [](Fields& row, const auto& item) {
        row.text("name", item.first);
        row.text("key", item.second);
    });
    body.list("forms", builtin_forms, quote_json);
    body.list("dependencies", doc.dependencies, quote_json);
    out.put('}');
}
} // namespace hap::driver

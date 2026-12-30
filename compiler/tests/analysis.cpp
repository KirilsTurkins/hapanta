#include "analysis/document.hpp"

#include <array>
#include <iostream>

namespace {
namespace fs = std::filesystem;
using namespace hap;
using analysis::Document;

void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}
const analysis::Symbol& target(const Document& doc, unsigned line, unsigned column) {
    auto ref = doc.reference(line, column);
    if (!ref)
        throw std::runtime_error("missing reference at " + std::to_string(line) + "," +
                                 std::to_string(column));
    return doc.symbols.at(ref->symbol);
}

Document inspect_workspace(const fs::path& dir) {
    const auto app = dir / "app.hap", library = dir / "maths.hap";
    const auto second = dir / "second.hap", bad = dir / "bad.hap";
    workspace::Snapshot snapshot({
        {app, "answer ← here.maths.Double 21\n"},
        {library, "⍝ Typed overloads.\r\nDouble n∷ℤ ⇐ n × 2\r\nDouble s∷text ⇐ s , s\r\nprivate ← 0\r\n"},
        {second, "unrelated ← 1\n"},
        {bad, "answer ← here.absent.Missing 0\n"},
    });
    workspace::Query q(snapshot);
    const auto& tree = q.parsed(library);
    require(tree.size() == 3 && &tree == &q.parsed(library), "strict dependency parse was lost");
#ifdef _WIN32
    require(&tree == &q.parsed(dir / "MATHS.hap"), "Windows source identity is case-insensitive");
#else
    require(!q.exists(dir / "MATHS.hap"), "Linux source identity is case-sensitive");
#endif

    const auto standard = dir / "standard";
    auto first = analysis::inspect(app, standard, snapshot);
    if (!first.diagnostics.empty())
        throw std::runtime_error(first.diagnostics.front().message);
    require(first.dependencies.contains(utf8(library)) && !first.dependencies.contains(utf8(app)),
            "wrong import set");
    require(first.aliases.contains("here.maths.Double") && !first.aliases.contains("here.maths.private"),
            "private implementation escaped");
    require(first.reference(1, 21) && !first.reference(1, 22),
            "reference lookup is not an exact token start");
    auto defs = first.definitions(*first.reference(1, 21));
    require(defs.size() == 2 && defs[0]->shared && defs[0]->at.line == 2 && defs[1]->at.line == 3,
            "overload definitions must have source order");
    require(defs[0]->documentation == "Typed overloads.", "declaration comments missing");
    auto dependency = analysis::inspect(library, standard, snapshot);
    require(target(dependency, 2, 1).key == defs[0]->key, "binding differs between modules");
    require(dependency.token_at(1, 1) && dependency.token_at(1, 1)->kind == TokenKind::comment &&
                !dependency.token_at(1, 2) && !dependency.line_at(0) && !dependency.line_at(5),
            "physical token lookup accepted a partial or missing token");

    auto missing = analysis::inspect(bad, standard, snapshot);
    require(missing.diagnostics.size() == 1 && missing.diagnostics[0].stage == analysis::Stage::resolution &&
                missing.dependencies.contains(utf8(dir / "absent.hap")),
            "failed import was not tracked");
    auto other = analysis::inspect(second, standard, snapshot);
    require(other.diagnostics.empty() && !other.dependencies.contains(utf8(library)) &&
                !other.dependencies.contains(utf8(dir / "absent.hap")),
            "dependencies leaked across inspections");
    require(other.dependencies.contains(utf8(dir / "package.hap")), "cached missing manifest was forgotten");
    require(&tree == &q.parsed(library), "dependency tree changed during inspection");
    return first;
}

void glyph_positions(const fs::path& dir) {
    const auto source = dir / "marks.hap";
    workspace::Snapshot snapshot({{source, "bytes ← b\"ok\"\ntextValue ← \"🚀\" ⍝ note\n"}});
    auto doc = analysis::inspect(source, dir / "standard", snapshot);
    require(doc.diagnostics.empty() && doc.lines.size() == 2, "cannot inspect quoted literals");
    const auto bytes = doc.classify(doc.lines[0], 2);
    const auto text = doc.classify(doc.lines[1], 2);
    const auto comment = doc.classify(doc.lines[1], 3);
    require(bytes.glyph && bytes.glyph == text.glyph && bytes.glyph_offset == 1 && text.glyph_offset == 0 &&
                bytes.glyph_at_end && text.glyph_at_end,
            "wrong quote positions");
    require(comment.glyph && !comment.glyph_at_end && !comment.glyph_offset,
            "comment body has a selectable glyph");
}

void incomplete_input(const fs::path& dir) {
    const auto app = dir / "app.hap";
    const auto lib = dir / "maths.hap";
    const auto use = dir / "use.hap";
    workspace::Snapshot sources({{lib, "Double n ⇐ n × 2\n"},
                                 {app, "base ← 12\n"
                                       "pending ← (3 +\n"
                                       "Calc n ←\n"
                                       "    part ← base + n\n"
                                       "    error ←\n"
                                       "    part + 1\n"
                                       "quoted ← \"unfinished\n"
                                       "again ← here.maths.Double base\n"
                                       "after ⇐ Calc again\n"},
                                 {use, "external ← here.app.after\n"}});
    auto doc = analysis::inspect(app, dir / "standard", sources);
    require(doc.diagnostics.size() == 3, "failed to recover three independent syntax errors");
    for (size_t i = 0; i < 3; ++i) {
        const auto& issue = doc.diagnostics[i];
        require(issue.at.line == std::array{2u, 5u, 7u}[i] && issue.stage == analysis::Stage::syntax,
                "wrong error order");
    }
    require(target(doc, 4, 12).key == target(doc, 1, 1).key && target(doc, 6, 5).key == target(doc, 4, 5).key,
            "lost a capture or local after a syntax error");
    require(target(doc, 8, 20).at.file == utf8(lib) && target(doc, 9, 9).key == target(doc, 3, 1).key,
            "lost an imported or recovered reference");
    require(!doc.reference(2, 1) && !doc.reference(5, 5) && !doc.reference(7, 1),
            "invented an invalid binding");
    auto consumer = analysis::inspect(use, dir / "standard", sources);
    require(!consumer.diagnostics.empty() && consumer.diagnostics.front().at.file == utf8(app),
            "recovered code was trusted in a dependency");
    try {
        workspace::Query(sources).parsed(app);
    } catch (const Diagnostic&) {
        return;
    }
    throw std::runtime_error("recovery polluted the strict parser cache");
}
} // namespace

int main() try {
    auto dir = hap::workspace::source_path(std::filesystem::current_path() / L"analysis 🚀 virtual");
    require(!std::filesystem::exists(dir), "test path already exists");
    auto doc = inspect_workspace(dir);
    require(target(doc, 1, 21).name == "Double", "borrowed a destroyed snapshot");
    incomplete_input(dir);
    glyph_positions(dir);
    require(!std::filesystem::exists(dir), "analysis wrote to a source path");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

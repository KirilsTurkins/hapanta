#include "analysis/index.hpp"
#include "workspace/bind.hpp"
#include "workspace/catalog.hpp"
#include "workspace/session.hpp"
#include "workspace/project.hpp"

#include <algorithm>

namespace hap::analysis {
namespace fs = std::filesystem;
namespace {
void report(Document& doc, Stage stage, const Span& at, const std::string& message) {
    unsigned length = 1;
    if (at.file == doc.file)
        if (const auto* token = doc.token_at(at.line, at.column))
            length = token->width;
    doc.diagnostics.push_back({stage, at, length, message});
}
} // namespace

const Line* Document::line_at(unsigned line) const {
    const auto number = [](const Line& row) { return row.tokens.front().at.line; };
    const auto row = std::ranges::lower_bound(lines, line, {}, number);
    return row == lines.end() || number(*row) != line ? nullptr : &*row;
}
const Token* Document::token_at(unsigned line, unsigned column) const {
    const auto* row = line_at(line);
    if (!row)
        return nullptr;
    const auto found =
        std::ranges::lower_bound(row->tokens, column, {}, [](const Token& t) { return t.at.column; });
    return found == row->tokens.end() || found->at.column != column ? nullptr : &*found;
}

Document inspect(const fs::path& file, const fs::path& installed, workspace::Snapshot& snapshot) {
    workspace::Query query(snapshot);
    const auto path = workspace::source_path(file);
    const auto& source = query.source(path);
    Document doc;
    doc.file = source.file;
    AnalysisScan scan;
    auto root = parse_for_analysis(source, scan);
    doc.lines = std::move(scan.lines);
    std::ranges::stable_sort(scan.errors, {}, [](const Diagnostic& e) { return e.where.line; });
    for (const auto& error : scan.errors)
        report(doc, Stage::syntax, error.where, error.message);

    Index index(doc);
    std::vector<SourceUnit> units;
    auto probes = index.module_probes();
    auto standard = installed;
    try {
        standard = workspace::inspection_library(path, installed, query);
        if (path.filename() == "workspace.hap" || path.filename() == "package.hap") {
            if (scan.errors.empty()) {
                const auto graph = query.packages(path.parent_path());
                graph->local.check_needs();
                if (path.filename() == "package.hap" && !graph->local.at(path.parent_path()) &&
                    !graph->external.at(path.parent_path()))
                    throw std::invalid_argument(
                        "cached package is outside the workspace lock. Run hapanta fetch");
            }
        } else {
            units = workspace::resolve_document(path, standard, query, root, probes);
        }
    } catch (const Diagnostic& e) {
        report(doc, Stage::resolution, e.where, e.message);
    } catch (const std::exception& e) {
        report(doc, Stage::resolution, Span{doc.file}, e.what());
    }
    index.declarations(source, root, units.empty() ? "" : units.back().module, true);
    index.imports(units, probes, standard, query);
    try {
        index.development(workspace::entry_grants(path, query));
    } catch (const std::exception&) {
        // Development profiles are optional and can be mid-edit.
    }
    if (!units.empty()) {
        try {
            sem::check(workspace::detach(std::move(units), false), index);
        } catch (const Diagnostic& e) {
            report(doc, Stage::checking, e.where, e.message);
        } catch (const std::exception& e) {
            report(doc, Stage::checking, Span{doc.file}, e.what());
        }
    }
    index.finish(root);
    doc.dependencies = query.dependencies();
    doc.dependencies.erase(doc.file);
    return doc;
}
} // namespace hap::analysis

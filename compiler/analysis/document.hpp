#pragma once

#include "analysis/language.hpp"
#include "common/shape.hpp"
#include "workspace/snapshot.hpp"

#include <set>

namespace hap::analysis {
// A result owns its data. It stays valid after the input snapshot,
// semantic scopes and generated IR have been released.
enum class Role { module, equation, value, parameter, dimension, grant };
struct Symbol {
    std::string name, key, signature, documentation;
    Role role;
    Span at;
    Position first, end;
    unsigned visible_from{}, visible_until{}, depth{};
    bool shared{};
    std::string type;
    std::optional<Shape> shape;
    bool form{}, effect{};
};
struct Reference {
    Position at;
    size_t symbol;
    bool declaration;
};
// One direct named application inside an equation. Indices refer to
// this document's symbols. The binding key groups overload cases.
struct Call {
    Position at;
    size_t caller, callee;
    unsigned valence;
};
enum class Stage { syntax, resolution, checking };
struct Problem {
    Stage stage;
    Span at;
    unsigned width;
    std::string message;
};
struct Document {
    std::string file;
    std::vector<Line> lines;
    std::vector<Symbol> symbols;
    std::vector<Reference> references;
    std::vector<Call> calls;
    std::map<std::string, std::string, std::less<>> aliases;
    std::set<std::string> dependencies;
    std::vector<Problem> diagnostics;

    Classification classify(const Line& line, size_t index) const;
    // One-based scalar coordinates, with exact token starts. Blank lines
    // and discarded text have no physical token row.
    const Line* line_at(unsigned line) const;
    const Token* token_at(unsigned line, unsigned column) const;
    const Reference* reference(unsigned line, unsigned column) const;
    std::vector<const Symbol*> definitions(const Reference& ref) const;
};

Document inspect(const std::filesystem::path& file, const std::filesystem::path& standard,
                 workspace::Snapshot& snapshot);
} // namespace hap::analysis

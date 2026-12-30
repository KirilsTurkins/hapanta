#pragma once

#include "analysis/document.hpp"
#include "semantics/frontend.hpp"
#include "workspace/packages.hpp"

#include <tuple>

namespace hap::analysis {
// Index the syntax first so a checked prefix and its documentation
// remain available when the next expression is incomplete.
class Index final : public sem::Observer {
    using Id = sem::SymbolId;
    using Site = std::tuple<std::string, unsigned, unsigned>;
    using Coordinate = std::pair<unsigned, unsigned>;
    Document& doc;
    std::map<Site, Id> names;
    std::map<Coordinate, Reference> occurrences;
    std::map<std::string, Id, std::less<>> exports;
    Id launch_parameter{};
    std::map<std::string, Id, std::less<>> grants;

    class Declarations;
    Id add(Symbol symbol);
    Id find(const Span& at) const;
    void record(Id id, const Span& at, bool declaration);
    Id declare(std::string_view name, const Span& at, sem::Facts facts, Id previous) override;
    void read(Id id, const Span& at) override;
    void paths(const E& expression, Id owner);
    void paths(const Block& block, Id owner);
    void standard_names(workspace::Query& snapshot, const std::filesystem::path& standard);

  public:
    explicit Index(Document& document) : doc(document) {}
    void declarations(const Source& source, const Block& block, std::string_view module, bool root);
    void development(const std::map<std::string, Span>& available);
    std::vector<workspace::ModuleProbe> module_probes() const;
    void imports(const std::vector<SourceUnit>& units, std::span<const workspace::ModuleProbe> probes,
                 const std::filesystem::path& standard, workspace::Query& snapshot);
    void finish(const Block& root);
};

} // namespace hap::analysis

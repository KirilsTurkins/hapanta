#include "release/describe.hpp"

#include "artifact/json.hpp"
#include "release/edition.hpp"

namespace hap::release {
void describe(std::ostream& out, const Application& app, bool machine, size_t component_notice_bytes) {
    using artifact::hex;
    const auto& m = app.manifest;
    const auto& graph = app.graph;
    if (machine) {
        out << '{';
        json::Fields root(out);
        root.count("format", format);
        root.count("graph", graph_revision);
        root.count("language", language);
        root.count("providers", provider_contract);
        root.text("producer", producer);
        root.text("edition", hex(edition_id()));
        root.text("id", m.id);
        root.text("version", m.version);
        root.text("identity", hex(app.identity));
        root.text("publisher", app.publisher.fingerprint);
        root.flag("entry", graph.entry());
        root.flag("outbox", m.outbox);
        root.count("sites", graph.sites());
        root.count("slots", graph.bindings().slots);
        root.count("links", graph.bindings().links.size());
        root.list("required", m.required, quote_json);
        root.list("optional", m.optional, quote_json);
        root.list("external", app.external_dependencies(), quote_json);
        root.records("modules", app.lock, [](json::Fields& row, const Dependency& d) {
            row.text("module", d.module);
            if (!d.version.empty())
                row.text("version", d.version);
            row.text("digest", hex(d.identity));
        });
        root.records("resources", m.resources, [](json::Fields& row, const auto& item) {
            row.text("name", item.first);
            row.count("size", item.second.size());
            row.text("digest", hex(artifact::sha256(artifact::view(item.second))));
        });
        root.count("noticeBytes", m.notice.size() + component_notice_bytes);
        out << "}\n";
        return;
    }
    out << m.id << ' ' << m.version << "  HIR " << format << "  " << producer << '\n'
        << "Release    " << hex(app.identity) << '\n'
        << "Publisher  "
        << (app.publisher.fingerprint.empty() ? "unsigned development" : app.publisher.fingerprint)
        << "\nEdition    " << hex(edition_id()) << '\n'
        << app.lock.size() << " modules, " << graph.sites() << " sites, " << graph.bindings().slots
        << " slots, " << graph.bindings().links.size() << " semantic edges\n";
    for (const auto& need : app.external_dependencies())
        out << "External   " << need << '\n';
    for (const auto& role : m.required)
        out << "Required   " << role << '\n';
    for (const auto& role : m.optional)
        out << "Optional   " << role << '\n';
    for (const auto& [key, data] : m.resources) {
        out << "Resource   ";
        quote_json(out, key);
        out << "  " << data.size() << " bytes\n";
    }
    for (const auto& row : app.lock) {
        out << "Module     ";
        quote_json(out, row.module);
        out << (row.version.empty() ? "" : "  " + row.version) << "  " << hex(row.identity) << '\n';
    }
}
} // namespace hap::release

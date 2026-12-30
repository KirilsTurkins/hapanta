#include "release/file.hpp"

#include "release/edition.hpp"
#include "hir/verify.hpp"
#include "hir/version.hpp"
#include "common/launch.hpp"
#include "common/names.hpp"

namespace hap::release {
namespace {
using namespace artifact;
constexpr std::string_view magic = "HAPANTA\x1a";
constexpr uint32_t sections = 3;
constexpr uint32_t directory = 36;
constexpr uint32_t payload = directory + sections * 44;
constexpr size_t max_graph = 96 * 1024 * 1024;
constexpr size_t max_manifest = 8 * 1024 * 1024;
constexpr size_t max_signature = 1024 * 1024;

void require(bool ok, std::string_view detail) {
    if (!ok)
        throw std::invalid_argument("invalid Hapanta release: " + std::string(detail));
}
void validate(const Manifest& m, const hir::Program& program) {
    require(hir::application_id(m.id) && hir::release_label(m.version), "invalid application ID or version");
    require(program.published(), "source graph cannot be released");
    require(program.entry() || (m.required.empty() && m.optional.empty() && m.resources.empty()),
            "roles and resources require an exported request Main");
    for (const auto& role : m.required)
        require(launch::known(role) && !m.optional.contains(role), "invalid or overlapping required role");
    for (const auto& role : m.optional)
        require(launch::known(role), "unknown optional role");
    require(!m.outbox || (m.required.contains("database") && m.required.contains("queue")),
            "a transactional queue requires both storage roles");
    require(m.resources.size() <= 4096, "too many resources");
    for (const auto& [key, bytes] : m.resources) {
        require(names::field(key) && key.size() <= hir::limit::identifier, "invalid resource name");
        hir::unicode(key);
    }
    require(m.notice.size() <= max_notice, "notice too large");
    hir::unicode(m.notice);
}

void roles(Writer& out, const Names& names) {
    out.u32(narrow(names.size()));
    for (const auto& name : names)
        out.text(name);
}
Names roles(Reader& in) {
    const auto n = in.count(std::size(launch::slots), 4);
    Names result;
    for (uint32_t i = 0; i < n; ++i) {
        auto slot = in.text(32);
        require(launch::known(slot) && (result.empty() || *result.rbegin() < slot), "role or role order");
        result.insert(std::move(slot));
    }
    return result;
}
Bytes metadata(const Manifest& m, const Lock& lock, bool entry) {
    Writer out;
    out.text(producer);
    out.raw(edition_id());
    out.text(m.id);
    out.text(m.version);
    out.octet(entry);
    out.octet(m.outbox);
    roles(out, m.required);
    roles(out, m.optional);
    out.u32(narrow(lock.size()));
    for (const auto& module : lock) {
        out.text(module.module);
        out.text(module.version);
        out.raw(module.identity);
    }
    out.text(m.notice);
    require(out.data().size() <= max_manifest, "manifest exceeds 8 MiB");
    return out.take();
}
bool metadata(View data, Manifest& m, Lock& lock) {
    require(data.size() <= max_manifest, "manifest exceeds 8 MiB");
    Reader in(data);
    require(in.text(128) == producer && in.digest() == edition_id(),
            "toolchain or standard edition mismatch, repack with the matching compiler");
    m.id = in.text(80);
    m.version = in.text(80);
    const auto entry = in.octet(), outbox = in.octet();
    require(entry <= 1 && outbox <= 1, "invalid launch contract");
    m.outbox = outbox != 0;
    m.required = roles(in);
    m.optional = roles(in);
    const auto n = in.count(hir::limit::modules, 40);
    for (uint32_t i = 0; i < n; ++i)
        lock.push_back({in.text(), in.text(64), in.digest()});
    m.notice = in.text(max_notice);
    in.finish();
    return entry != 0;
}
Bytes assets(const Fields& resources) {
    Writer out;
    out.u32(narrow(resources.size()));
    for (const auto& [name, content] : resources) {
        out.text(name);
        out.raw(sha256(view(content)));
        out.text(content);
    }
    require(out.data().size() <= max_resources, "resources exceed 128 MiB");
    return out.take();
}
Fields assets(View data) {
    require(data.size() <= max_resources, "resources exceed 128 MiB");
    Reader in(data);
    const auto n = in.count(4096, 40);
    Fields result;
    for (uint32_t i = 0; i < n; ++i) {
        auto key = in.text();
        require(result.empty() || result.rbegin()->first < key, "resource order");
        const auto id = in.digest();
        auto bytes = in.text(max_resources);
        require(sha256(view(bytes)) == id, "resource digest mismatch");
        result.emplace(std::move(key), std::move(bytes));
    }
    in.finish();
    return result;
}
} // namespace

artifact::Bytes pack(const hir::Program& graph, const Manifest& m, std::string_view certificate) {
    validate(m, graph);
    Lock lock;
    const auto terms = encode(graph, lock);
    require(terms.size() <= max_graph, "graph exceeds 96 MiB");
    const auto description = metadata(m, lock, graph.entry());
    const auto resources = assets(m.resources);
    const std::array<View, sections> contents{description, terms, resources};
    Writer out;
    out.raw(view(magic));
    out.u32(format);
    out.u32(graph_revision);
    out.u32(language);
    out.u32(provider_contract);
    out.u32(certificate.empty() ? 0u : 1u);
    out.u32(sections);
    out.u32(narrow(payload + description.size() + terms.size() + resources.size()));
    uint32_t tag = 0;
    size_t cursor = payload;
    for (const auto data : contents) {
        out.u32(++tag);
        out.u32(narrow(cursor));
        out.u32(narrow(data.size()));
        out.raw(sha256(data));
        cursor += data.size();
    }
    for (const auto data : contents)
        out.raw(data);
    const auto signature = certificate.empty() ? Bytes{} : sign(out.data(), certificate);
    const auto digest = sha256(out.data());
    out.raw(digest);
    out.blob(signature);
    return out.take();
}

Application open(artifact::View file, Trust trust) {
    require(file.size() <= maximum && file.size() >= payload + 36, "file size");
    Reader in(file);
    require(std::ranges::equal(in.raw(magic.size()), view(magic)), "missing HIR magic");
    require(in.u32() == format && in.u32() == graph_revision && in.u32() == language &&
                in.u32() == provider_contract,
            "incompatible schema or language, repack with Hapanta " HAPANTA_VERSION);
    const auto flags = in.u32();
    require(flags <= 1 && in.u32() == sections, "unknown flags or section count");
    const auto length = in.u32();
    require(length >= payload && length <= file.size() - 36, "signed length");
    const auto body = file.first(length);
    Reader trailer(file.subspan(length));
    require(trailer.digest() == sha256(body), "content digest mismatch");
    const auto signature = trailer.blob(max_signature);
    trailer.finish();
    require(signature.empty() == (flags == 0), "inconsistent signature marker");
    Signer publisher;
    if (flags)
        publisher = authenticate(body, signature);
    else if (trust != Trust::development)
        throw std::invalid_argument("unsigned development release requires explicit --allow-unsigned");

    size_t cursor = payload;
    std::array<View, sections> contents;
    for (uint32_t i = 0; i < sections; ++i) {
        require(in.u32() == i + 1 && in.u32() == cursor, "section tag, offset or order");
        const auto size = in.u32();
        require(size <= body.size() - cursor, "section bounds");
        contents[i] = body.subspan(cursor, size);
        require(in.digest() == sha256(contents[i]), "section digest mismatch");
        cursor += size;
    }
    require(cursor == length && contents[1].size() <= max_graph, "unclaimed data or oversized graph");
    Lock lock;
    Manifest manifest;
    const auto entry = metadata(contents[0], manifest, lock);
    auto graph = hir::admit(decode(contents[1], lock), edition());
    require(entry == graph.entry(), "entry mismatch");
    manifest.resources = assets(contents[2]);
    validate(manifest, graph);
    // The directory authenticates exact component digests and sizes.
    // Re-signing identical components preserves the application identity.
    return {std::move(manifest), std::move(lock), std::move(graph),
            sha256(body.subspan(directory, payload - directory)), std::move(publisher)};
}

Names Application::external_dependencies() const {
    Names result;
    for (const auto& op : graph.providers()) {
        if (op == "hp_std_transport_Quic")
            result.insert("MsQuic for std.net.quic.Exchange");
        else if (op == "hp_std_analysis_Batch")
            result.insert("developer compiler for std.dev.analysis.Inspect");
        else if (op == "hp_std_supervision_Build")
            result.insert("developer compiler for std.dev.debug.Prepare");
    }
    return result;
}

void Application::approve(const Fields& grants) const {
    for (const auto& [role, config] : grants) {
        if (!manifest.required.contains(role) && !manifest.optional.contains(role))
            throw std::invalid_argument("undeclared release role " + role);
        if (config.size() > 32768 || config.find('\0') != config.npos)
            throw std::invalid_argument("invalid grant configuration for " + role);
        hir::unicode(config);
    }
    for (const auto& role : manifest.required)
        if (!grants.contains(role))
            throw std::invalid_argument("missing required release role " + role);
    if (manifest.outbox) {
        auto db = std::string_view(grants.at("database"));
        if (db.starts_with("sql:"))
            db.remove_prefix(4);
        if (db.empty() || db == ":memory:" || db != grants.at("queue"))
            throw std::invalid_argument("transactional outbox requires shared storage");
    }
}
} // namespace hap::release

#include "workspace/archive.hpp"
#include "common/json_quote.hpp"
#include "common/unicode.hpp"
#include "hir/version.hpp"

#include <algorithm>
#include <sstream>

namespace hap::workspace::dist {
namespace fs = std::filesystem;
using namespace artifact;
namespace {
constexpr std::string_view magic = "HAPLIB\x1a";
constexpr uint32_t format = 1;
constexpr size_t max_members = 256, max_modules = 4096, max_edges = 4096;
void require(bool ok, const std::string& reason) {
    if (!ok)
        throw std::invalid_argument("invalid Hapanta library: " + reason);
}
void word(std::string_view value) {
    require(!value.empty() && value.size() <= 96, "invalid identifier length");
    auto lines = lex({"library identifier", std::string(value)});
    require(lines.size() == 1 && lines.front().tokens.size() == 1 &&
                lines.front().tokens.front().kind == TokenKind::name &&
                lines.front().tokens.front().text == value,
            "expected one identifier");
}
void identity(const std::string& name) {
    require(!name.empty() && name.size() <= 200 && name.front() != '$' && name.front() != '/' &&
                name.back() != '/' && name.find("//") == name.npos &&
                name.find_first_of("\\:\"") == name.npos &&
                std::ranges::none_of(name, [](unsigned char ch) { return ch < 32 || ch == 127; }),
            "invalid bundled package name");
    (void)path_from_utf8(name);
}
bool source_text(std::string_view text) {
    for (size_t pos = 0; pos < text.size();)
        if (scalar_at(text, pos) <= 0)
            return false;
    return true;
}
void validate(const Archive& archive) {
    library_name(archive.name);
    require(hir::library_version(archive.version), "expected an exact library version such as 1.5");
    require(archive.members.contains(archive.name) && !archive.members.at(archive.name).info.modules.empty(),
            "missing public package or exposed modules");
    require(archive.members.size() <= max_members && archive.dependencies.size() <= max_libraries,
            "too many packages");
    for (const auto& [name, dep] : archive.dependencies) {
        validate(dep);
        require(name == dep.name && !archive.members.contains(name), "conflicting dependency " + name);
    }
    size_t modules = 0, edges = 0, size = 0;
    for (const auto& [name, member] : archive.members) {
        identity(name);
        const auto& info = member.info;
        require(name == info.name && info.owner.empty(), "invalid package identity");
        require(!member.sources.empty() && member.sources.size() <= max_modules - modules, "module count");
        modules += member.sources.size();
        require(info.needs.size() <= max_edges - edges, "dependency count");
        edges += info.needs.size();
        for (const auto& [alias, dep] : info.needs) {
            word(alias);
            require(alias != "std" && alias != "here" && alias != "native", "reserved alias " + alias);
            require(archive.members.contains(dep.name) || archive.dependencies.contains(dep.name),
                    "unbound published dependency " + dep.name);
        }
        std::set<fs::path, PathOrder> unique;
        for (const auto& [stem, source] : member.sources) {
            module_name(stem);
            require(unique.insert(path_from_utf8(stem)).second, "ambiguous module name " + stem);
            require(source.size() <= max_source && source.size() <= max_archive - size && source_text(source),
                    "source size or encoding");
            size += source.size();
        }
        for (const auto& stem : info.modules)
            require(member.sources.contains(stem), "missing exposed module " + stem);
    }
    // A publisher may include private packages only through explicit edges.
    std::set<std::string> seen;
    std::vector<std::string> pending{archive.name};
    while (!pending.empty()) {
        auto name = std::move(pending.back());
        pending.pop_back();
        if (!seen.insert(name).second)
            continue;
        if (auto found = archive.members.find(name); found != archive.members.end())
            for (const auto& [_, dep] : found->second.info.needs)
                pending.push_back(dep.name);
    }
    require(seen.size() == archive.members.size() + archive.dependencies.size(), "unreachable package");
}
} // namespace

void module_name(std::string_view stem) {
    word(stem);
    auto upper = std::string(stem);
    for (auto& ch : upper)
        if (ch >= 'a' && ch <= 'z')
            ch = static_cast<char>(ch - 'a' + 'A');
    require(upper != "PACKAGE" && upper != "WORKSPACE" && upper != "AUX" && upper != "CON" &&
                upper != "NUL" && upper != "PRN" &&
                !(upper.size() == 4 && (upper.starts_with("COM") || upper.starts_with("LPT")) &&
                  upper[3] >= '0' && upper[3] <= '9'),
            "reserved module name " + std::string(stem));
}

std::string package_text(const manifest::Package& info) {
    std::ostringstream result;
    result << "⟨name: ";
    quote_json(result, info.name);
    result << ", needs: ⟨";
    std::string_view separator;
    for (const auto& [key, dep] : info.needs) {
        result << separator << key << ": ";
        quote_json(result, dep.name);
        separator = ", ";
    }
    result << "⟩, exposes: [";
    separator = "";
    for (const auto& name : info.modules) {
        result << separator;
        quote_json(result, name);
        separator = " ⋄ ";
    }
    result << "]⟩\n";
    return result.str();
}

Bytes encode(const Archive& archive) {
    validate(archive);
    Writer out;
    out.raw(view(magic));
    out.u32(format);
    out.text(archive.name);
    out.text(archive.version);
    out.u32(narrow(archive.dependencies.size()));
    for (const auto& [name, pin] : archive.dependencies) {
        out.text(name);
        out.text(pin.release);
        out.text(pin.sha256);
    }
    out.u32(narrow(archive.members.size()));
    for (const auto& [name, member] : archive.members) {
        out.text(name);
        out.u32(narrow(member.info.needs.size()));
        for (const auto& [alias, dep] : member.info.needs) {
            out.text(alias);
            out.text(dep.name);
        }
        out.u32(narrow(member.sources.size()));
        for (const auto& [stem, source] : member.sources) {
            out.text(stem);
            out.octet(member.info.modules.contains(stem) ? 1 : 0);
            out.text(source);
        }
    }
    require(out.data().size() <= max_archive, "archive exceeds 64 MiB");
    return out.take();
}

Archive decode(View bytes, const fs::path& directory) {
    Reader in(bytes);
    require(bytes.size() <= max_archive && std::ranges::equal(in.raw(magic.size()), view(magic)) &&
                in.u32() == format,
            "unsupported .hlib format");
    Archive archive;
    archive.name = in.text(200);
    archive.version = in.text(64);
    auto dependencies = in.count(max_libraries, 12);
    while (dependencies--) {
        Pin pin{in.text(200), in.text(512), in.text(64)};
        require(archive.dependencies.emplace(pin.name, pin).second, "duplicate dependency");
    }
    size_t edges = 0, modules = 0;
    const auto members = in.count(max_members, 12);
    for (uint32_t i = 0; i < members; ++i) {
        auto name = in.text(200);
        auto [found, inserted] = archive.members.try_emplace(name);
        require(inserted, "duplicate package");
        auto& member = found->second;
        auto& info = member.info;
        info.name = name;
        info.directory = directory / ("p" + std::to_string(i));
        info.library = archive.name;
        info.published = archive.version;
        auto needs = in.count(max_edges - edges, 8);
        edges += needs;
        while (needs--) {
            auto alias = in.text(96);
            manifest::Need need{in.text(200), Span{utf8(info.directory / "package.hap")}};
            require(info.needs.emplace(alias, std::move(need)).second, "duplicate dependency alias");
        }
        auto count = in.count(max_modules - modules, 9);
        modules += count;
        while (count--) {
            auto stem = in.text(96);
            const auto exposed = in.octet();
            require(exposed <= 1, "invalid visibility");
            if (exposed)
                info.modules.insert(stem);
            require(member.sources.emplace(stem, in.text(max_source)).second, "duplicate module");
        }
    }
    in.finish();
    validate(archive);
    return archive;
}
} // namespace hap::workspace::dist

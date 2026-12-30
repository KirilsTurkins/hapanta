#include "release/edition.hpp"
#include "common/standard.hpp"
#include "hir/verify.hpp"

#include <set>

namespace hap::release {
namespace {
using namespace artifact;
struct Row {
    std::string group;
    Digest digest;
};
struct Unit {
    std::map<std::string, std::pair<std::string, std::string>> imports;
    std::vector<Row> rows;
};

[[noreturn]] void reject(const std::string& module) {
    throw std::invalid_argument("untrusted standard definition or import in " + module);
}

void references(const E& x, std::set<std::string>& used) {
    if (!x)
        return;
    if (x->kind == Syntax::field)
        used.insert(qualified_name(x));
    for (const auto& a : x->args)
        references(a, used);
}
void references(const Block& block, std::set<std::string>& used) {
    for (const auto& s : block) {
        references(s.left, used);
        references(s.right, used);
        references(s.value, used);
        references(s.body, used);
    }
}

// Authenticate whole overload groups and all their laws in edition
// order. A digest of one permitted clause in isolation is insufficient.
// Source positions and program-local numeric module IDs are excluded.
class Edition final : public hir::Authority {
    std::map<std::string, Unit> trusted;
    std::set<std::string> adapters;

    void verify(const hir::Module& unit, const hir::Modules& modules) const {
        const auto entry = trusted.find(unit.module);
        if (entry == trusted.end() || unit.body.empty())
            reject(unit.module);
        const auto& original = entry->second;
        std::set<std::string> selected;
        for (const auto& s : unit.body)
            selected.insert(family(s));
        auto next = unit.body.begin();
        for (const auto& row : original.rows) {
            if (!selected.contains(row.group))
                continue;
            if (next == unit.body.end() || fingerprint(*next) != row.digest)
                reject(unit.module);
            ++next;
        }
        if (next != unit.body.end())
            reject(unit.module);
        std::set<std::string> used;
        references(unit.body, used);
        size_t edges = 0;
        for (const auto& [alias, link] : original.imports) {
            if (!used.contains(alias))
                continue;
            const auto target = unit.imports.find(alias);
            if (target == unit.imports.end() || modules.at(target->second.owner.index).module != link.first ||
                target->second.member != link.second)
                reject(unit.module);
            ++edges;
        }
        if (edges != unit.imports.size())
            reject(unit.module);
    }

  public:
    Digest identity;
    explicit Edition(View data) : identity(sha256(data)) {
        Reader in(data);
        (void)in.digest(); // Includes the native operation contract in the edition identity.
        const auto native = in.count(hir::limit::statements, 4);
        for (uint32_t i = 0; i < native; ++i)
            adapters.insert(in.text());
        const auto n = in.count(hir::limit::modules);
        for (uint32_t i = 0; i < n; ++i) {
            auto& unit = trusted[in.text()];
            const auto imports = in.count(hir::limit::imports);
            for (uint32_t j = 0; j < imports; ++j) {
                auto alias = in.text(4 * hir::limit::identifier);
                auto owner = in.text();
                unit.imports.emplace(std::move(alias), std::pair{std::move(owner), in.text()});
            }
            const auto rows = in.count(hir::limit::statements, 36);
            for (uint32_t j = 0; j < rows; ++j)
                unit.rows.push_back({in.text(), in.digest()});
        }
        in.finish();
    }

    void authenticate(const hir::Modules& modules) const override {
        for (const auto& unit : modules) {
            if (unit.standard()) {
                verify(unit, modules);
                continue;
            }
            std::set<std::string> used;
            references(unit.body, used);
            for (const auto& ref : used) {
                if (standard::lookup(ref)) {
                    if (adapters.contains(ref) == unit.imports.contains(ref))
                        reject(unit.module);
                }
            }
            for (const auto& [alias, target] : unit.imports) {
                if (!used.contains(alias))
                    reject(unit.module);
                const auto& owner = modules.at(target.owner.index);
                if (owner.standard() || alias.starts_with("std.")) {
                    const auto* api = standard::lookup(alias);
                    if (!api || owner.module != "$std/" + std::string(api->stem))
                        reject(unit.module);
                }
            }
        }
    }
};

#ifndef _WIN32
extern "C" const uint8_t hapanta_edition[];
extern "C" const uint64_t hapanta_edition_size;
#endif
const Edition& catalog() {
#ifdef _WIN32
    static const Edition value(resource(41151));
#else
    static const Edition value(View(hapanta_edition, hapanta_edition_size));
#endif
    return value;
}
} // namespace

const hir::Authority& edition() {
    return catalog();
}
const artifact::Digest& edition_id() {
    return catalog().identity;
}
} // namespace hap::release

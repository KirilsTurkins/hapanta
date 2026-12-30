#include "workspace/catalog.hpp"
#include "workspace/snapshot.hpp"
#include "common/standard.hpp"

#include <algorithm>
#include <set>

namespace hap::workspace {
namespace fs = std::filesystem;
namespace {
// A pure equation may return a private request directly. Wrapping it in a
// second deferred equation would hide the original runner's preflight hook.
// Accept only a single call whose signature proves the result is a request.
bool returns_request(const Stmt& s) {
    if (s.effect)
        return true;
    if (!s.value || s.value->kind != Syntax::call)
        return false;
    const auto& args = s.value->args;
    const auto* op = standard::provider(qualified_name(args[0]));
    return op && op->request() && op->dyad() == bool(args[1]);
}
} // namespace

fs::path inspection_library(const fs::path& file, const fs::path& installed, Query& query) {
    // A package can be nested under any number of subject directories.
    // Only the checkout's package tree with a matching catalog is eligible.
    auto dir = file.parent_path();
    while (dir.filename() != "packages" || dir.parent_path().filename() != "library") {
        if (dir == dir.root_path())
            return installed;
        dir = dir.parent_path();
    }
    const auto library = dir.parent_path();
    if (file.extension() != ".hap")
        return installed;
    auto check = [&](const fs::path& source, const fs::path& expected) {
        // Record catalog inputs in this query as well as Hapanta sources.
        // Never read a larger, unrelated file as an edition declaration.
        if (!query.exists(source) || !query.exists(expected) ||
            fs::file_size(source) != fs::file_size(expected) ||
            query.source(source).text != query.source(expected).text)
            throw std::invalid_argument("rebuild the toolchain to inspect the changed library catalog " +
                                        utf8(source));
    };
    const auto providers = library.parent_path() / "common" / "providers.def";
    if (!query.exists(providers))
        return installed;
    check(providers, installed / "native" / "common" / "providers.def");
    static const auto owners = [] {
        std::set<std::string_view> names;
        for (const auto& [_, member] : standard::modules())
            names.insert(member.owner);
        return names;
    }();
    for (auto owner : owners)
        check(dir / owner / "public.def", installed / "packages" / owner / "public.def");
    return library;
}

bool available_provider([[maybe_unused]] std::string_view symbol) {
#ifdef _WIN32
    return true;
#else
    static constexpr std::string_view providers[]{
#include "runtime_providers.inc"
    };
    static_assert(std::is_sorted(std::begin(providers),std::end(providers)));
    return std::binary_search(std::begin(providers),std::end(providers),symbol);
#endif
}
// Only installed public modules can bind a native provider. Resolve the
// choice while loading the edition, before pruning or lowering either
// implementation. A fault at run time must never switch implementations.
void select_providers(Block& body) {
    for (auto& s : body) {
        const auto& x = s.value;
        if (s.kind != Statement::definition || !x || x->kind != Syntax::call ||
            qualified_name(x->args.front()) != "native.platform.Select")
            continue;
        const auto& choices = x->args[2];
        if (s.shared || x->args[1] || !choices || choices->kind != Syntax::record ||
            choices->labels.size() != 2 || choices->labels[0] != "provider" || choices->labels[1] != "portable")
            fail(s.at, "expected a local provider choice with provider and portable verbs");
        const auto* provider = standard::provider(qualified_name(choices->args[0]));
        auto fallback = qualified_name(choices->args[1]);
        if (!provider || provider->request() || provider->data() || fallback.empty() ||
            fallback.starts_with("native."))
            fail(s.at, "expected a pure native operation and a Hapanta verb");
        bool available = available_provider("hp_" + std::string(provider->target));
        s.value = E(choices->args[available ? 0 : 1]);
    }
}

// An installed source module must agree with the pinned public interface.
// This is checked even when an application only asks for one equation.
std::map<std::string, StandardDefinition, std::less<>> definitions(const Block& block,
                                                                   std::string_view module) {
    std::map<std::string, StandardDefinition, std::less<>> out;
    const auto* source = standard::source_module(module);
    if (!source)
        throw std::invalid_argument("unknown standard source " + std::string(module));
    const auto prefix = std::string(source->name) + ".";
    for (auto& s : block) {
        if (!s.shared || (s.kind != Statement::definition && s.kind != Statement::equation))
            continue;
        auto name = prefix + s.name;
        auto member = standard::lookup(name);
        if (!member)
            fail(s.at, "unknown standard declaration " + name);
        bool direct = s.kind == Statement::definition &&
                      qualified_name(s.value) == "native." + std::string(module) + "." + s.name;
        if (member->data()) {
            if (s.kind != Statement::definition || direct)
                fail(s.at, "expected standard value " + name);
        } else if (!direct && (s.kind != Statement::equation || member->dyad() != bool(s.left) ||
                               member->request() != returns_request(s))) {
            fail(s.at, "wrong valence or request marker for " + name);
        }
        auto [i, added] = out.emplace(name, StandardDefinition{s.at.line, direct});
        if (!added && (direct || i->second.native))
            fail(s.at, "duplicate native declaration " + name);
    }
    for (auto& [name, member] : standard::catalog())
        if (member.stem == module && !out.contains(std::string(name)))
            throw std::invalid_argument("missing standard declaration " + std::string(name));
    return out;
}
std::filesystem::path standard_module(const std::filesystem::path& root, std::string_view query) {
    if (const auto* module = standard::module(query))
        return root / "packages" / module->owner / (std::string(module->stem) + ".hap");
    if (const auto* member = standard::lookup(query))
        return root / "packages" / member->owner / (std::string(member->stem) + ".hap");
    throw std::invalid_argument("unknown standard module or member " + std::string(query) +
                                standard::path_hint(query));
}
} // namespace hap::workspace

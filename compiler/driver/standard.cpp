#include "driver/standard.hpp"
#include "driver/process.hpp"
#include "workspace/catalog.hpp"
#include "workspace/library.hpp"
#include "workspace/packages.hpp"
#include "workspace/project.hpp"
#include "common/standard.hpp"
#include "common/host_calls.hpp"

#include <algorithm>
#include <iostream>
#include <set>

namespace hap::driver {
namespace fs = std::filesystem;
namespace {
using Names = std::set<std::string>;
void references(const E& x, Names& words) {
    if (!x)
        return;
    if (x->kind == Syntax::name)
        words.insert(x->text);
    if (x->kind == Syntax::field) {
        auto name = qualified_name(x);
        if (name.starts_with("native.") && std::count(name.begin(), name.end(), '.') == 2)
            words.insert(name);
    }
    for (auto& a : x->args)
        references(a, words);
}
void references(const Stmt& stmt, Names& words) {
    references(stmt.value, words);
    references(stmt.left, words);
    references(stmt.right, words);
    for (auto& part : stmt.body)
        references(part, words);
}
struct Document {
    Source source;
    Block body;
    std::map<std::string, workspace::StandardDefinition, std::less<>> declarations;
    explicit Document(const fs::path& file)
        : source(Source::read(file)), body(parse(source)),
          declarations(workspace::definitions(body, utf8(file.stem()))) {
        workspace::select_providers(body);
    }
    Names providers(const std::string& requested) const {
        Names words{requested.substr(requested.rfind('.') + 1)};
        for (size_t last = 0; last != words.size();) {
            last = words.size();
            for (auto& stmt : body)
                if (words.contains(stmt.name))
                    references(stmt, words);
        }
        std::erase_if(words, [](auto& name) { return !name.starts_with("native."); });
        return words;
    }
};
void print(const Source& source, unsigned line, bool path_only, bool cpp) {
    if (path_only) {
        std::cout << source.file << '\n';
        return;
    }
    std::cout << (cpp ? "// " : "⍝ ") << source.file;
    if (line)
        std::cout << ':' << line;
    std::cout << '\n' << source.text;
    if (!source.text.ends_with('\n'))
        std::cout << '\n';
}
void adapter(const fs::path& root, const std::string& name, bool path_only, std::set<fs::path>& emitted) {
    const auto split = name.rfind('.');
    const auto module = name.substr(7, split - 7), verb = name.substr(split + 1);
    const auto marker = module + "," + verb;
    const auto runtime = root / "native";
    auto show = [&](const fs::path& file, std::string_view needle, std::string_view alternative = {}) {
        auto source = Source::read(file);
        auto at = source.text.find(needle);
        if (at == std::string::npos && !alternative.empty())
            at = source.text.find(alternative);
        if (at == std::string::npos)
            return false;
        auto line =
            1u + static_cast<unsigned>(std::count(source.text.begin(), source.text.begin() + at, '\n'));
        if (emitted.insert(file).second)
            print(source, line, path_only, true);
        return true;
    };
    if (module == "windows" && host::find("native.windows." + verb)) {
        if (show(runtime / "common" / "host_calls.hpp", "," + verb + ",")) {
            const auto system = runtime / "standard" / "system";
            show(system / "system.cpp", "hp_system(");
            const auto file = host::find("native.windows." + verb)->access == host::Access::file;
            show(system / (file ? "files.cpp" : "time.cpp"), "host::Import");
            return;
        }
    } else if (module == "console" || name == "native.process.Arguments") {
        if (show(runtime / "platform/console.cpp", "hp_io("))
            return;
    } else {
        const auto entry = "HAP_STD(" + marker + ")";
        const auto runner = "HAP_RUNNER(" + marker + ",";
        auto search = [&](const fs::path& folder) {
            for (const auto& file : fs::directory_iterator(folder))
                if (file.path().extension() == ".cpp" && !file.is_symlink() && file.is_regular_file() &&
                    show(file.path(), entry, runner))
                    return true;
            return false;
        };
        for (const auto& domain : fs::directory_iterator(runtime / "standard"))
            if (!domain.is_symlink() && domain.is_directory() && search(domain.path()))
                return;
        if (search(runtime / "platform"))
            return;
    }
    throw std::invalid_argument(name + " has no direct native entry. Inspect the declaring Hapanta module");
}
} // namespace
int standard_command(int argc, wchar_t** argv) {
    enum class View { declarations, bindings, packages, modules, helpers };
    View view = View::declarations;
    bool path_only = false, cpp = false;
    bool listing = std::wstring_view(argv[1]) == L"standard";
    std::string requested;
    fs::path entry;
    for (int i = 2; i < argc; ++i) {
        std::wstring_view token(argv[i]);
        if (listing && token == L"--packages" && view == View::declarations && entry.empty())
            view = View::packages;
        else if (listing && token == L"--modules" && view == View::declarations && entry.empty())
            view = View::modules;
        else if (listing && token == L"--helpers" && view == View::declarations && entry.empty())
            view = View::helpers;
        else if (listing && token == L"--bindings" && view == View::declarations)
            view = View::bindings;
        else if (listing && token == L"--used" && (view == View::declarations || view == View::bindings)) {
            if (!entry.empty() || !requested.empty() || i + 1 == argc)
                throw std::invalid_argument("expected standard --used FILE_OR_DIRECTORY");
            entry = argv[++i];
            if (fs::is_directory(entry)) {
                auto selected = workspace::project(entry);
                if (selected.entry.empty())
                    throw std::invalid_argument("project needs an entry module");
                entry /= selected.entry + L".hap";
            }
            if (!fs::is_regular_file(entry))
                throw std::invalid_argument("missing source " + utf8(entry));
        } else if (!listing && token == L"--native")
            cpp = true;
        else if (!listing && token == L"--path")
            path_only = true;
        else if (entry.empty() && requested.empty() && !token.starts_with(L"--"))
            requested = utf8(fs::path(argv[i]));
        else
            throw std::invalid_argument("invalid standard source argument");
    }
    if (view == View::modules)
        return standard_modules(requested);
    if (!listing && requested.empty())
        throw std::invalid_argument("expected std.module or std.module.Member");
    auto root = tools() / "standard";
    if (view == View::helpers)
        return standard_helpers(root, requested);
    if (view == View::packages)
        return standard_packages(root, requested);
    std::set<fs::path> emitted;
    if (!listing && requested.starts_with("native.")) {
        const auto public_name = standard::adapter_name(requested);
        if (!host::find(requested) && !standard::provider(requested) && !standard::lookup(public_name))
            throw std::invalid_argument("unknown native operation " + requested);
        adapter(root, requested, path_only, emitted);
        return 0;
    }
    // An exact module selects only its members. A namespace without
    // members selects its children for inventory and binding reports.
    const bool family = listing && requested.starts_with("std.") && !standard::module(requested) &&
                        !standard::children(requested).empty();
    const auto prefix = requested + ".";
    const auto selected = [&](std::string_view name) {
        return requested.empty() || requested == name || requested == name.substr(0, name.rfind('.')) ||
               (family && name.starts_with(prefix));
    };
    std::set<std::string> members;
    if (!entry.empty())
        members = workspace::used_standard(workspace::resolve(entry, root));
    if (view == View::bindings) {
        if (entry.empty()) {
            for (const auto& [name, _] : standard::catalog())
                if (selected(name))
                    members.emplace(name);
            if (members.empty())
                throw std::invalid_argument("unknown or uninstalled standard module or member " + requested +
                                            standard::path_hint(requested));
        }
        size_t direct = 0, indirect = 0;
        for (const auto& [name, row] : workspace::standard_bindings(root, members)) {
            direct += row.direct;
            indirect += !row.direct && !row.calls.empty();
            std::cout << name << "  " << (row.direct ? "native" : "Hapanta");
            for (const auto& provider : row.calls)
                std::cout << "  " << provider;
            std::cout << '\n';
        }
        std::cout << "members=" << members.size() << "  Hapanta=" << members.size() - direct
                  << "  without-bindings=" << members.size() - direct - indirect
                  << "  via-bindings=" << indirect << "  direct-native=" << direct << '\n';
        return 0;
    }
    std::map<fs::path, Document> files;
    workspace::Library library(root);
    size_t shown = 0;
    for (auto& [name, member] : standard::catalog()) {
        auto module = name.substr(0, name.rfind('.'));
        if (!selected(name))
            continue;
        if (!entry.empty() && !members.contains(std::string(name)))
            continue;
        auto file = root / "packages" / member.owner / (std::string(member.stem) + ".hap");
        if (!fs::is_regular_file(file))
            throw std::invalid_argument("missing installed file " + utf8(file));
        library.require(member.owner);
        auto& doc = files.try_emplace(file, file).first->second;
        auto pos = doc.declarations.find(name);
        if (pos == doc.declarations.end())
            continue;
        if (!listing) {
            if (cpp) {
                if (requested == module)
                    throw std::invalid_argument("--native needs a specific member");
                auto names = doc.providers(requested);
                if (names.empty())
                    throw std::invalid_argument(requested + " is written in Hapanta. Use hapanta source " +
                                                requested);
                for (auto& provider : names)
                    adapter(root, provider, path_only, emitted);
            } else
                print(doc.source, requested == module ? 0 : pos->second.line, path_only, false);
            return 0;
        }
        std::cout << name << "  " << member.owner << "  " << member.stage << "  "
                  << (member.data()   ? "value"
                      : member.dyad() ? "dyad"
                                      : "monad")
                  << "  " << member.access << "  " << (pos->second.native ? "native" : "Hapanta") << "  "
                  << utf8(file.lexically_relative(root)) << ':' << pos->second.line << '\n';
        ++shown;
    }
    if (!shown && entry.empty())
        throw std::invalid_argument("unknown or uninstalled standard module or member " + requested +
                                    standard::path_hint(requested));
    return 0;
}
} // namespace hap::driver

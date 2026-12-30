#include "driver/standard.hpp"
#include "common/standard.hpp"
#include "workspace/library.hpp"
#include "workspace/packages.hpp"

#include <iostream>
#include <map>
#include <stdexcept>
#include <string_view>

namespace hap::driver {
namespace fs = std::filesystem;
namespace {
bool matches(std::string_view path, std::string_view root, char separator) {
    return !root.empty() && (path == root || (path.size() > root.size() && path.starts_with(root) &&
                                              path[root.size()] == separator));
}

} // namespace

// The module view lists public paths. Package inspection additionally
// follows manifest imports and shows the peer interface of each owner.
int standard_modules(const std::string& requested) {
    bool found = false;
    for (const auto& [name, module] : standard::modules()) {
        const auto package = "hapanta/" + std::string(module.owner);
        if (!requested.empty() && !(requested.starts_with("std.") && matches(name, requested, '.')) &&
            !(requested.starts_with("hapanta/") && matches(package, requested, '/')))
            continue;
        std::cout << name << "  " << package << "  " << module.stem << ".hap  " << module.members << '\n';
        found = true;
    }
    if (!found)
        throw std::invalid_argument("unknown public standard module or family " + requested +
                                    standard::path_hint(requested));
    return 0;
}

int standard_helpers(const fs::path& root, const std::string& requested) {
    if (!requested.empty()) {
        workspace::Library library(root);
        bool found = false;
        for (const auto& owner : library.owners())
            if (matches("hapanta/" + owner, requested, '/')) {
                found = true;
                break;
            }
        if (!found)
            throw std::invalid_argument("missing standard workspace member " + requested);
    }
    for (const auto& [name, info] : workspace::standard_helpers(root)) {
        const auto module = name.substr(0, name.rfind('.'));
        const auto owner = "hapanta/" + module.substr(0, module.rfind('/'));
        if (!requested.empty() && !matches(owner, requested, '/'))
            continue;
        std::cout << "hapanta/" << name << "  " << info.callers.size() << "  packages/" << module
                  << ".hap:" << info.line << "  ";
        if (info.callers.empty())
            std::cout << '-';
        std::string_view separator;
        for (const auto& caller : info.callers) {
            std::cout << separator << caller;
            separator = ",";
        }
        std::cout << '\n';
    }
    return 0;
}

// This report describes the manifest graph. The --used report instead
// describes the equation closure of a particular application.
int standard_packages(const fs::path& root, const std::string& requested) {
    workspace::Library library(root);
    if (requested.empty()) {
        for (const auto& owner : library.owners())
            library.require(owner);
        for (const auto& [_, member] : standard::modules())
            library.require(member.owner);
    } else if (requested.starts_with("hapanta/")) {
        const std::string_view family = std::string_view(requested).substr(8);
        bool found = false;
        for (const auto& owner : library.owners()) {
            if (!matches(owner, family, '/'))
                continue;
            library.require(owner);
            found = true;
        }
        if (!found)
            throw std::invalid_argument("missing standard workspace member " + std::string(family));
    } else if (const auto* exact = standard::module(requested)) {
        library.require(exact->owner);
    } else if (const auto* member = standard::lookup(requested)) {
        library.require(member->owner);
    } else if (requested.starts_with("std.") && !standard::children(requested).empty()) {
        for (const auto path : standard::children(requested))
            library.require(standard::module(path)->owner);
    } else {
        throw std::invalid_argument("unknown standard module or member " + requested +
                                    standard::path_hint(requested));
    }
    for (const auto& [owner, p] : library.loaded()) {
        std::cout << p.name << "  ";
        std::string_view separator;
        if (p.modules.empty())
            std::cout << '-';
        for (const auto& module : p.modules) {
            const auto* path = standard::source_module(module);
            std::cout << separator << (path ? path->name : std::string_view(module));
            separator = ",";
        }
        for (const auto& [alias, need] : p.needs)
            std::cout << "  " << alias << '=' << need.name;
        std::cout << '\n';
    }
    return 0;
}
} // namespace hap::driver

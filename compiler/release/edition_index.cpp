#include "release/edition.hpp"

#include "workspace/bind.hpp"
#include "workspace/catalog.hpp"
#include "workspace/packages.hpp"
#include "common/host_calls.hpp"
#include "common/standard.hpp"

#include <algorithm>
#include <iostream>

namespace hap::release {
namespace {
using namespace artifact;
void operations(Writer& out) {
    for (const auto& [name, member] : standard::catalog()) {
        out.text(name);
        out.text(member.target);
        out.octet(static_cast<uint8_t>(member.signature));
        out.text(member.stage);
        out.text(member.owner);
        out.text(member.access);
        out.text(member.stem);
    }
    for (const auto& op : host::imports) {
        out.text(op.verb);
        out.text(op.owner);
        out.octet(static_cast<uint8_t>(op.access));
        out.octet(static_cast<uint8_t>(op.abi));
    }
#define HAP_PROVIDER(m, n, s) out.text(#m "." #n "." #s);
#include "common/providers.def"
#undef HAP_PROVIDER
}
void generate(const std::filesystem::path& library, const std::filesystem::path& output,
              const std::filesystem::path& resource) {
    const auto modules = workspace::detach(workspace::edition_sources(library), false);
    Writer catalog;
    Writer contract;
    operations(contract);
    catalog.raw(sha256(contract.data()));
    // Freeze which public members are true native adapters. An
    // untrusted application cannot drop a dependency and force an
    // ordinary Hapanta equation down a native-looking path.
    std::vector<std::string> adapters;
    for (const auto& unit : modules)
        if (unit.module.starts_with("$std/"))
            for (const auto& [name, decl] :
                 workspace::definitions(unit.body, std::string_view(unit.module).substr(5)))
                if (decl.native)
                    adapters.push_back(name);
    catalog.u32(narrow(adapters.size()));
    for (const auto& name : adapters)
        catalog.text(name);
    catalog.u32(narrow(modules.size()));
    size_t rows = 0;
    for (const auto& unit : modules) {
        if (!unit.standard())
            throw std::invalid_argument("foreign module in standard edition");
        catalog.text(unit.module);
        catalog.u32(narrow(unit.imports.size()));
        for (const auto& [alias, target] : unit.imports) {
            catalog.text(alias);
            catalog.text(modules.at(target.owner.index).module);
            catalog.text(target.member);
        }
        const auto definition = [](const Stmt& s) { return s.kind != Statement::test; };
        catalog.u32(narrow(static_cast<size_t>(std::ranges::count_if(unit.body, definition))));
        for (const auto& s : unit.body) {
            if (!definition(s))
                continue;
            catalog.text(family(s));
            catalog.raw(fingerprint(s));
            ++rows;
        }
    }
    publish(output, catalog.data());
    // Use a relative filename so build paths cannot enter the embedded data.
#ifdef _WIN32
    publish(resource, view("41151 RCDATA \"hapanta-edition.bin\"\r\n"));
#elif defined(__APPLE__)
    publish(resource, view(R"asm(.section __TEXT,__const
.private_extern _hapanta_edition
_hapanta_edition:
.incbin "hapanta-edition.bin"
Lend_edition:
.balign 8
.private_extern _hapanta_edition_size
_hapanta_edition_size:
.quad Lend_edition - _hapanta_edition
)asm"));
#else
    publish(resource, view(R"asm(.section .rodata.hapanta_edition, "a", @progbits
.globl hapanta_edition
.hidden hapanta_edition
hapanta_edition:
.incbin "hapanta-edition.bin"
.Lend_edition:
.balign 8
.globl hapanta_edition_size
.hidden hapanta_edition_size
hapanta_edition_size:
.quad .Lend_edition - hapanta_edition
.section .note.GNU-stack,"",@progbits
)asm"));
#endif
    std::cout << "Bound " << rows << " standard statements in " << modules.size() << " modules, edition "
              << hex(sha256(catalog.data())) << '\n';
}
} // namespace
} // namespace hap::release

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) try {
#else
int main(int argc, char** argv) try {
#endif
    if (argc != 4)
        throw std::invalid_argument("expected edition source, catalog and resource paths");
    hap::release::generate(argv[1], argv[2], argv[3]);
} catch (const std::exception& e) {
    std::cerr << "standard edition: " << e.what() << '\n';
    return 1;
}

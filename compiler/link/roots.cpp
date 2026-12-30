#include "artifact/bytes.hpp"
#include "common/host_calls.hpp"
#include "object/image.hpp"
#include "link/profiles.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iostream>
#include <set>
#include <vector>

namespace hap::linker {
namespace {
using namespace artifact;
using Roots = std::set<std::string>;

// The first linker member of an MS COFF archive is a big-endian
// count, one offset per public symbol and NUL-terminated symbol names.
// Inspect only the first-party runtime archive at toolchain build time.
Roots exports(const std::filesystem::path& library) {
    std::ifstream input(library, std::ios::binary);
    std::array<char, 68> header{};
    if (!input.read(header.data(), header.size()))
        throw std::invalid_argument("cannot read runtime archive header");
    const std::string_view text(header.data(), header.size());
    if (!text.starts_with("!<arch>\n/ ") || text.substr(66, 2) != "`\n")
        throw std::invalid_argument("missing runtime archive index");
    size_t size{};
    const auto field = text.substr(56, 10);
    const auto [end, ec] = std::from_chars(field.data(), field.data() + field.size(), size);
    if (ec != std::errc{} || end == field.data() ||
        !std::all_of(end, field.data() + field.size(), [](char c) { return c == ' '; }) || size < 4 ||
        size > maximum)
        throw std::invalid_argument("bad runtime archive member size");
    // Only the index belongs in memory. The object members can be much
    // larger than the limit for any individual support artifact.
    std::string member(size, '\0');
    if (!input.read(member.data(), static_cast<std::streamsize>(size)))
        throw std::invalid_argument("truncated runtime archive index");
    const std::string_view table(member);
    size_t count = 0;
    for (size_t i = 0; i < 4; ++i)
        count = (count << 8) | static_cast<unsigned char>(table[i]);
    if (count > (table.size() - 4) / 5)
        throw std::invalid_argument("bad runtime archive symbol count");
    auto names = table.substr(4 + 4 * count);
    Roots roots;
    for (size_t i = 0; i < count; ++i) {
        const auto n = names.find('\0');
        if (n == names.npos)
            throw std::invalid_argument("unterminated runtime symbol");
        const auto name = names.substr(0, n);
        if (name.starts_with("hp_")) {
            if (name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") !=
                name.npos)
                throw std::invalid_argument("invalid runtime symbol");
            roots.emplace(name);
        }
        names.remove_prefix(n + 1);
    }
    // The encoder calls the toolchain's stack probe for frames spanning
    // a guard page. It lives in the static CRT, outside hap_core.lib.
    roots.emplace("__chkstk");
    for (const auto& api : host::imports)
        roots.emplace(api.external);
    if (!roots.contains("hp_call") || !roots.contains("hp_launch") || !roots.contains("hp_grant_argv"))
        throw std::invalid_argument("incomplete runtime archive");
    return roots;
}

// Build a link-only contribution with two unbound tail branches. Nothing
// here is an application and the platform link has no PE entry point.
// Only the destination linker supplies the two local branch destinations.
void prepare(const Roots& catalog, const std::filesystem::path& output, const profile::Profile& selected) {
    std::vector<std::string> roots;
    roots.reserve(catalog.size());
    for (const auto& symbol : catalog)
        if (profile::eligible(symbol, selected))
            roots.push_back(symbol);
    obj::Image anchors;
    using enum obj::Area;
    auto& code = anchors[text].bytes;
    for (const auto name : {"hapanta_entry", "hapanta_requirements"}) {
        anchors.define(name, text, true, true);
        code.insert(code.end(), {0xe9, 0, 0, 0, 0, 0x0f, 0x0b, 0xcc});
    }
    anchors.define("hapanta_runtime_table", data, true);
    auto& bytes = anchors[data].bytes;
    const auto magic = view("HapantaRuntime01");
    bytes.insert(bytes.end(), magic.begin(), magic.end());
    obj::put32(bytes, narrow(roots.size()));
    for (auto symbol : {"wmainCRTStartup", "hapanta_entry", "hapanta_requirements"})
        anchors.reference(data, symbol, obj::Fixup::rva);
    Writer index;
    index.u32(narrow(roots.size()));
    for (const auto& symbol : roots) {
        anchors.reference(data, symbol, obj::Fixup::rva);
        index.text(symbol);
    }
    const std::string stem(selected.name);
    publish(output / (stem + ".obj"), obj::coff(anchors));
    publish(output / (stem + ".names"), index.data());
    std::cout << stem << "  " << roots.size() << " runtime and import roots\n";
}
} // namespace
} // namespace hap::linker

int wmain(int argc, wchar_t** argv) try {
    if (argc != 3)
        throw std::invalid_argument("expected LIB OUTPUT_DIRECTORY");
    const auto catalog = hap::linker::exports(argv[1]);
    for (const auto& profile : hap::linker::profile::profiles)
        hap::linker::prepare(catalog, argv[2], profile);
} catch (const std::exception& e) {
    std::cerr << "support roots: " << e.what() << '\n';
    return 1;
}

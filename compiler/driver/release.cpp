#include "driver/release.hpp"

#include "artifact/json.hpp"
#include "driver/link.hpp"
#include "driver/pack.hpp"
#include "driver/process.hpp"
#include "release/describe.hpp"
#include "release/edition.hpp"
#include "release/project.hpp"
#include "workspace/bind.hpp"
#include "workspace/packages.hpp"
#include "workspace/project.hpp"

#include <iostream>
#include <sstream>

namespace hap::driver {
namespace fs = std::filesystem;
namespace {
using Word = std::wstring_view;
std::string value(Word input) {
    const auto bytes = fs::path(input).u8string();
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}
std::string read_data(const fs::path& file, size_t limit) {
    const auto bytes = artifact::read(file, limit);
    return {bytes.begin(), bytes.end()};
}
void write_map(const fs::path& file, const release::SourceMap& locations, const release::Application& package,
               bool force) {
    std::ostringstream stream;
    stream << '{';
    json::Fields root(stream);
    root.text("release", artifact::hex(package.identity));
    root.records("sites", locations, [](json::Fields& row, const release::Location& location) {
        const auto& at = location.where;
        row.count("id", at.site.value);
        row.text("file", at.file);
        row.count("line", at.line);
        row.count("column", at.column);
        row.count("utf16Column", at.utf16_column);
        if (!location.name.empty())
            row.text("name", location.name);
    });
    stream << "}\n";
    artifact::publish(file, artifact::view(stream.str()), force);
}

struct Options {
    fs::path input, output, map;
    release::Manifest manifest;
    std::string certificate;
    bool force = false;
};
Options options(int argc, wchar_t** argv) {
    Options opts;
    opts.input = argv[2];
    auto& m = opts.manifest;
    std::vector<fs::path> inputs;
    size_t remaining = release::max_resources;
    bool project_roles = false;
    bool version = false;
    for (int i = 3; i < argc; ++i) {
        const Word arg = argv[i];
        if (arg == L"--force" && !opts.force) {
            opts.force = true;
            continue;
        }
        if (arg == L"--project-roles" && !project_roles) {
            project_roles = true;
            continue;
        }
        if (++i == argc || !*argv[i])
            throw std::invalid_argument("missing value for " + value(arg));
        const Word val = argv[i];
        if (arg == L"-o" && opts.output.empty())
            opts.output = val;
        else if (arg == L"--id" && m.id.empty())
            m.id = value(val);
        else if (arg == L"--app-version" && !version) {
            version = true;
            m.version = value(val);
        } else if (arg == L"--source-map" && opts.map.empty())
            opts.map = val;
        else if (arg == L"--sign-cert" && opts.certificate.empty())
            opts.certificate = value(val);
        else if (arg == L"--notice") {
            if (m.notice.size() >= release::max_notice)
                throw std::invalid_argument("notice too large");
            const auto& file = inputs.emplace_back(val);
            m.notice += read_data(file, release::max_notice - m.notice.size() - 1) + "\n";
        } else if (arg == L"--require" || arg == L"--optional") {
            auto& roles = arg == L"--require" ? m.required : m.optional;
            if (!roles.insert(value(val)).second)
                throw std::invalid_argument("duplicate release role");
        } else if (arg == L"--resource") {
            const auto eq = val.find(L'=');
            if (!eq || eq == val.npos || eq + 1 == val.size())
                throw std::invalid_argument("expected --resource NAME=FILE");
            const auto& file = inputs.emplace_back(val.substr(eq + 1));
            const auto [item, inserted] = m.resources.try_emplace(value(val.substr(0, eq)));
            if (!inserted)
                throw std::invalid_argument("duplicate resource name");
            item->second = read_data(file, remaining);
            remaining -= item->second.size();
        } else
            throw std::invalid_argument("unknown or repeated pack option " + value(arg));
    }
    if (opts.output.empty())
        throw std::invalid_argument("pack requires -o FILE.hir");
    if (fs::is_directory(opts.input)) {
        const auto root = fs::canonical(opts.input);
        opts.input = project_release(root, project_roles, m, inputs, remaining);
    } else if (project_roles)
        throw std::invalid_argument("--project-roles requires a project directory");
    if (opts.input.extension() != L".hap")
        throw std::invalid_argument("pack requires a .hap source or an application directory");
    inputs.emplace_back(opts.input);
    preflight(opts.output, L".hir", opts.force, inputs);
    inputs.emplace_back(opts.output);
    preflight(opts.map, L".json", opts.force, inputs);
    if (m.id.empty())
        m.id = utf8(opts.output.stem());
    return opts;
}
} // namespace

fs::path project_release(const fs::path& root, bool project_roles, release::Manifest& manifest,
                         std::vector<fs::path>& inputs, size_t& remaining, workspace::Query* sources) {
    const auto project = workspace::project(root, project_roles, sources);
    if (project.entry.empty())
        throw std::invalid_argument("missing package entry, use an explicit application source");
    for (const auto& [key, file] : project.resources) {
        inputs.emplace_back(file);
        const auto [item, inserted] = manifest.resources.try_emplace(key);
        if (!inserted)
            throw std::invalid_argument("duplicate resource name");
        item->second = read_data(file, remaining);
        remaining -= item->second.size();
    }
    if (project_roles) {
        for (const auto& name : project.grants)
            manifest.required.insert(value(name));
        manifest.outbox = project.transactional_queue;
    }
    return root / (project.entry + L".hap");
}

int release_command(int argc, wchar_t** argv) {
    if (argc < 3)
        throw std::invalid_argument("expected pack SOURCE -o FILE.hir or inspect-release FILE.hir [--json]");
    if (Word(argv[1]) == L"inspect-release") {
        if (argc != 3 && !(argc == 4 && Word(argv[3]) == L"--json"))
            throw std::invalid_argument("expected inspect-release FILE.hir [--json]");
        const auto app = release::open(artifact::read(argv[2]), release::Trust::development);
        release::describe(std::cout, app, argc == 4);
        return std::cout ? 0 : 1;
    }
    const auto opts = options(argc, argv);
    const auto source = workspace::bind(workspace::resolve(opts.input, tools() / "standard"));
    release::SourceMap map;
    const auto graph = release::project(source, release::edition(), opts.map.empty() ? nullptr : &map);
    const auto bytes = release::pack(graph, opts.manifest, opts.certificate);
    // Re-admit the exact bytes that will be shipped. Nothing in this
    // path requires a receipt, a CPU plan, the native linker or a launch.
    const auto app = release::open(bytes, opts.certificate.empty() ? release::Trust::development
                                                                   : release::Trust::publisher);
    if (!opts.map.empty())
        write_map(opts.map, map, app, opts.force);
    artifact::publish(opts.output, bytes, opts.force);
    std::cout << "Packed " << utf8(opts.output) << "  " << app.lock.size() << " modules  " << bytes.size()
              << " bytes\nRelease " << artifact::hex(app.identity) << '\n';
    if (opts.certificate.empty())
        std::cout << "Unsigned development release. Local compilation requires --allow-unsigned.\n";
    return 0;
}
} // namespace hap::driver

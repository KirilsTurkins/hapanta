#include "driver/libraries.hpp"

#include "driver/library_json.hpp"
#include "driver/process.hpp"
#include "driver/project.hpp"
#include "fetch/github.hpp"
#include "hir/version.hpp"
#include "pipeline/library.hpp"
#include "workspace/dependencies.hpp"
#include "workspace/project.hpp"

#include <algorithm>
#include <iostream>

namespace hap::driver {
namespace fs = std::filesystem;
namespace dist = workspace::dist;
namespace {
using Word = std::wstring_view;
using Args = std::span<wchar_t*>;
bool option(Args args, Word name) {
    for (Word arg : args) {
        if (arg == L"--")
            break;
        if (arg == name)
            return true;
    }
    return false;
}
void require(bool ok, const char* message) {
    if (!ok)
        throw std::invalid_argument(message);
}

void dependencies(Args args, bool fetch, bool json) {
    bool locked = false, offline = false, authenticated = false;
    fs::path directory;
    for (Word word : args) {
        if (word == L"--json")
            continue;
        if (word == L"--locked" && fetch && !locked)
            locked = true;
        else if (word == L"--offline" && fetch && !offline)
            offline = true;
        else if (word == L"--github-auth" && fetch && !authenticated)
            authenticated = true;
        else {
            require(
                !word.empty() && !word.starts_with('-') && directory.empty(),
                "usage: hapanta workspace [DIRECTORY] [--json] or fetch [DIRECTORY] [--locked] [--offline | --github-auth] [--json]");
            directory = word;
        }
    }
    require(!authenticated || !offline, "--offline and --github-auth cannot be combined");
    if (directory.empty())
        directory = ".";
    if (directory.filename() == "workspace.hap" && fs::is_regular_file(directory))
        directory = fs::absolute(directory).parent_path();
    require(fs::is_directory(directory), "expected a workspace directory");
    const auto workspace = dist::discover(directory);
    require(!workspace.file.empty(), "no workspace.hap in this directory or its parents");
    dist::Installation installation;
    if (fetch) {
        dist::Restore options;
        options.locked = locked;
#ifdef _WIN32
        if (!offline)
            options.download = [authenticated](const dist::Pin& pin) {
                return fetch::github(pin, fetch::https, authenticated);
            };
#else
        if (!offline)
            options.download = [authenticated](const dist::Pin&) -> artifact::Bytes {
                if (authenticated)
                    throw std::invalid_argument(
                        "HAPANTA_GITHUB_TOKEN authentication requires the GitHub transport");
                throw std::invalid_argument("This host currently requires a populated offline library cache");
            };
#endif
        installation = dist::fetch(workspace, options);
    }
    const auto& pins = fetch ? installation.pins : workspace.libraries;
    if (json)
        return library_json::graph(workspace, fetch ? &installation : nullptr);
    std::cout << "Workspace " << utf8(workspace.file) << '\n';
    if (!fetch)
        for (const auto& [name, package] : workspace.packages)
            std::cout << "  " << name << "  " << utf8(package.directory) << '\n';
    if (!fetch) {
        for (const auto& [name, profile] : workspace.profiles)
            std::cout << "  profile " << name << "  " << profile.base << "  " << profile.cpu << '\n';
        for (const auto& [name, task] : workspace.tasks)
            std::cout << "  task " << name << "  " << task.action << '\n';
    }
    for (const auto& [name, pin] : pins) {
        std::cout << "  " << name << "  " << dist::asset(pin.release).version << "  ";
        if (fetch)
            std::cout << (installation.downloaded.contains(name) ? "downloaded" : "cached") << "  "
                      << pin.sha256;
        else
            std::cout << pin.release;
        std::cout << '\n';
    }
    if (fetch)
        std::cout << "Verified " << pins.size() << " libraries"
                  << (installation.changed ? ", updated workspace.lock" : "") << '\n';
}

void inspect(Args args, bool json) {
    fs::path path;
    for (Word arg : args) {
        if (arg == L"--json")
            continue;
        require(path.empty() && !arg.starts_with('-'), "usage: hapanta inspect-library FILE.hlib [--json]");
        path = arg;
    }
    require(!path.empty() && path.extension() == ".hlib", "expected a .hlib file");
    const auto bytes = artifact::read(path, dist::max_archive);
    const auto library = dist::decode(bytes, {});
    if (json)
        return library_json::archive(path, library, bytes, true);
    std::cout << "Library " << library.name << ' ' << library.version << "  " << bytes.size()
              << " bytes\nSHA-256  " << artifact::hex(artifact::sha256(bytes)) << '\n';
    for (const auto& [name, member] : library.members)
        for (const auto& [stem, source] : member.sources) {
            const bool published = name == library.name && member.info.modules.contains(stem);
            std::cout << (published ? "  public   " : "  private  ") << name << '/' << stem << ".hap  "
                      << source.size() << " bytes\n";
        }
    for (const auto& [name, pin] : library.dependencies)
        std::cout << "  requires " << name << ' ' << pin.release << "  " << pin.sha256 << '\n';
}

void publish(Args args, bool json) {
    fs::path directory, output;
    std::string version;
    bool force = false;
    for (size_t i = 0; i < args.size(); ++i) {
        const Word arg = args[i];
        if (arg == L"--library" && version.empty() && i + 1 < args.size())
            version = utf8(fs::path(args[++i]));
        else if (arg == L"-o" && output.empty() && i + 1 < args.size())
            output = args[++i];
        else if (arg == L"--force" && !force)
            force = true;
        else if (arg == L"--json")
            continue;
        else if (directory.empty() && !arg.starts_with('-'))
            directory = arg;
        else
            throw std::invalid_argument(
                "usage: hapanta build DIRECTORY --library VERSION [-o NAME.hlib] [--force] [--json]");
    }
    require(hir::library_version(version), "expected an exact library version such as 1.5 or 1.5.0");
    require(fs::is_directory(directory), "build --library requires a package directory");
    auto archive = pipeline::library(directory, tools() / "standard");
    archive.version = version;
    auto bytes = dist::encode(archive);
    if (output.empty())
        output = path_from_utf8(archive.name.substr(archive.name.rfind('/') + 1) + "-" + version + ".hlib");
    require(output.extension() == ".hlib", "library output must end in .hlib");
    require_local_project_path(output);
    require(force || !fs::exists(output), "library output exists. Use --force to replace it");
    artifact::publish(output, bytes, force);
    if (json)
        return library_json::archive(output, archive, bytes, false);
    std::cout << "Built " << archive.name << ' ' << version << "  " << utf8(output) << "\nSHA-256  "
              << artifact::hex(artifact::sha256(bytes)) << '\n';
}
} // namespace

std::optional<int> libraries(int argc, wchar_t** argv) {
    const Word command = argv[1];
    const Args args{argv + 2, static_cast<size_t>(argc - 2)};
    const bool json = option(args, L"--json");
    try {
        if (command == L"fetch" || command == L"workspace")
            dependencies(args, command == L"fetch", json);
        else if (command == L"inspect-library")
            inspect(args, json);
        else if (command == L"build" && option(args, L"--library"))
            publish(args, json);
        else if (command == L"check" && (argc == 3 || (argc == 4 && Word(argv[3]) == L"--no-opt")) &&
                 fs::is_regular_file(fs::path(argv[2]) / "package.hap") &&
                 workspace::project(argv[2], false).entry.empty()) {
            const auto checked = pipeline::library(argv[2], tools() / "standard", argc == 3);
            std::cout << "Checked library " << checked.name << '\n';
        } else
            return {};
        return std::cout ? 0 : 1;
    } catch (const Diagnostic& e) {
        if (!json)
            throw;
        library_json::failure(e);
        return 1;
    } catch (const std::exception& e) {
        if (!json)
            throw;
        library_json::failure(e);
        return 1;
    }
}
} // namespace hap::driver

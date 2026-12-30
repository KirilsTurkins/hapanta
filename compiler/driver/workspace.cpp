#include "driver/workspace.hpp"

#include "driver/library_json.hpp"
#include "driver/workspace/command.hpp"

#include <algorithm>
#include <charconv>
#include <iostream>
#include <thread>

namespace hap::driver {
namespace {
namespace fs = std::filesystem;
using Word = std::wstring_view;

std::string value(Word word) {
    const auto raw = fs::path(word).u8string();
    return {reinterpret_cast<const char*>(raw.data()), raw.size()};
}
// A starter's root is both a package and a workspace. Keep explicit
// directory builds local unless the caller asks for a workspace operation.
// Do not scan past a native option, its value could look like a selector.
bool workspace_options(Word command, int argc, wchar_t** argv) {
    for (int i = 3; i < argc; ++i) {
        const Word arg = argv[i];
        if (arg == L"--no-opt" || arg == L"--force")
            continue;
        if (arg == L"--profile")
            return command != L"test" || i + 1 >= argc || Word(argv[i + 1]) != L"integration";
        return arg == L"--plan" || arg == L"--json" || arg == L"--list" || arg == L"--target" ||
               arg == L"--package" || arg == L"--dependents" || arg == L"--jobs" || arg == L"--keep-going" ||
               arg == L"--allow-run";
    }
    return false;
}
int help(Word command) {
    const auto name = value(command);
    std::cout << "Usage  hapanta " << name << " [workspace.hap] [OPTIONS]\n";
    if (command == L"build")
        std::cout << "       hapanta build FILE_OR_DIRECTORY [-o PROGRAM] [--force]\n"
                     "       hapanta build DIRECTORY --library VERSION [-o FILE.hlib]\n";
    else if (command == L"test" || command == L"check")
        std::cout << "       hapanta " << name << " FILE_OR_DIRECTORY [--no-opt]\n";
    std::cout << "\nWith no path, search for the nearest workspace.hap.\n";
    if (command == L"verify")
        std::cout << "Check the selected packages, run their tests, then build if both stages passed.\n";
    if (command == L"clean")
        std::cout
            << "Remove managed products of the selected profile. Preserve modified files and dependencies.\n";
    std::cout << "\nWorkspace options\n"
                 "  --plan                Preview steps, dependencies and outputs without writing files\n"
                 "  --json                Write one machine-readable report\n"
                 "  --package NAME        Select a package and its dependencies. Repeat to combine roots\n"
                 "  --dependents          Include consumers of the selected packages\n"
                 "  --profile NAME        Select release (default), dev, debug or a declared profile\n";
    if (command != L"clean")
        std::cout << "  --jobs N|auto         Use 1-64 workers or auto (default, up to 4 threads)\n"
                     "  --keep-going          Finish independent work after a failure\n"
                     "  --no-opt              Disable optimization in the selected profile\n";
    if (command == L"build" || command == L"verify")
        std::cout << "  --force               Rebuild and replace existing regular outputs\n";
    if (command == L"build")
        std::cout << "  --list                Show available targets and profiles\n"
                     "  --target NAME         Select a workflow. Repeat to combine targets\n"
                     "  --allow-run           Allow selected run tasks to execute project applications\n"
                     "  --grant ROLE[=VALUE]  Bind a capability for one selected run target. Repeat for more\n"
                     "  -- ARGS...            Append literal arguments to that run target\n"
                     "\nExamples\n"
                     "  hapanta build --target verify --jobs auto\n"
                     "  hapanta build --package shop/prices --dependents --plan --json\n";
    return std::cout ? 0 : 1;
}
workspaces::Options options(Word command, int argc, wchar_t** argv, int first) {
    workspaces::Options result;
    result.clean = command == L"clean";
    // Keep several compilation units in flight without multiplying the peak
    // memory of large optimizations by the entire machine's core count.
    const auto automatic = std::clamp(std::thread::hardware_concurrency(), 1u, 4u);
    if (!result.clean)
        result.jobs = automatic;
    auto& selection = result.selection;
    std::set<Word> seen;
    auto add = [](std::vector<std::string>& values, const std::string& name) {
        if (std::ranges::find(values, name) != values.end())
            throw std::invalid_argument("duplicate workspace selection " + name);
        values.push_back(name);
    };
    for (int i = first; i < argc; ++i) {
        const Word arg = argv[i];
        if (arg == L"--" && command == L"build") {
            if (i + 1 == argc)
                throw std::invalid_argument("expected run arguments after --");
            while (++i < argc)
                result.run_arguments.push_back(value(argv[i]));
            break;
        }
        if (!seen.insert(arg).second && arg != L"--package" && arg != L"--target" && arg != L"--grant")
            throw std::invalid_argument("repeated workspace option " + value(arg));
        auto next = [&] {
            if (++i == argc || !*argv[i] || Word(argv[i]).starts_with(L"--"))
                throw std::invalid_argument("expected a value for " + value(arg));
            return value(argv[i]);
        };
        if (arg == L"--json")
            result.json = true;
        else if (arg == L"--plan")
            result.plan = true;
        else if (arg == L"--list" && command == L"build")
            result.list = true;
        else if (arg == L"--package")
            add(selection.packages, next());
        else if (arg == L"--dependents")
            selection.dependents = true;
        else if (arg == L"--profile")
            selection.profile = next();
        else if (arg == L"--target" && command == L"build")
            add(selection.targets, next());
        else if (arg == L"--force" && (command == L"build" || command == L"verify"))
            result.force = true;
        else if (arg == L"--grant" && command == L"build")
            result.run_grants.push_back(next());
        else if (arg == L"--allow-run" && command == L"build")
            result.allow_run = true;
        else if (arg == L"--no-opt" && !result.clean)
            result.optimize = false;
        else if (arg == L"--keep-going" && !result.clean)
            result.keep_going = true;
        else if (arg == L"--jobs" && !result.clean) {
            const auto count = next();
            if (count == "auto")
                result.jobs = automatic;
            else {
                const auto end = count.data() + count.size();
                const auto [last, error] = std::from_chars(count.data(), end, result.jobs);
                if (error != std::errc{} || last != end || !result.jobs || result.jobs > 64)
                    throw std::invalid_argument("--jobs expects auto or a number from 1 to 64");
            }
        } else
            throw std::invalid_argument("unsupported workspace option " + value(arg) + " for " +
                                        value(command) + ". See hapanta --help");
    }
    if (result.list && (!result.run_arguments.empty() || seen.size() != (result.json ? 2u : 1u)))
        throw std::invalid_argument("use hapanta build [workspace.hap] --list [--json]");
    if (selection.dependents && selection.packages.empty())
        throw std::invalid_argument("--dependents requires --package NAME");
    if (selection.targets.empty())
        selection.targets.push_back(value(command));
    return result;
}
} // namespace

std::optional<int> workspace_command(int argc, wchar_t** argv) {
    const Word command = argv[1];
    if (command != L"check" && command != L"build" && command != L"test" && command != L"verify" &&
        command != L"clean")
        return {};
    if (argc == 3 && Word(argv[2]) == L"--help")
        return help(command);
    const bool implicit = argc == 2 || Word(argv[2]).starts_with(L"--");
    const bool specific = command == L"verify" || command == L"clean";
    bool json = false;
    for (int i = 2; i < argc && Word(argv[i]) != L"--"; ++i)
        json |= Word(argv[i]) == L"--json";
    try {
        fs::path path;
        if (implicit) {
            path = workspace::manifest::nearest_workspace(fs::current_path());
            if (path.empty())
                throw std::invalid_argument("no workspace.hap in this directory or its parents");
            path = path.parent_path();
        } else {
            path = argv[2];
            if (path.filename() == "workspace.hap" && fs::is_regular_file(path))
                path = fs::absolute(path).parent_path();
            else if (!fs::is_directory(path) || !fs::is_regular_file(path / "workspace.hap") ||
                     (!specific && fs::is_regular_file(path / "package.hap") &&
                      !workspace_options(command, argc, argv))) {
                if (specific)
                    throw std::invalid_argument("expected workspace.hap or a workspace directory");
                return {};
            }
        }
        const auto request = options(command, argc, argv, implicit ? 2 : 3);
        return workspaces::execute(fs::canonical(path), request);
    } catch (const Diagnostic& e) {
        if (!json)
            throw;
        library_json::failure(e);
    } catch (const std::exception& e) {
        if (!json)
            throw;
        library_json::failure(e);
    }
    return 1;
}
} // namespace hap::driver

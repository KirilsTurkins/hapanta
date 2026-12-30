#include "driver/account.hpp"
#include "driver/build.hpp"
#include "driver/inspection.hpp"
#include "driver/libraries.hpp"
#include "driver/link.hpp"
#include "driver/process.hpp"
#include "driver/project.hpp"
#include "driver/release.hpp"
#include "driver/standard.hpp"
#include "driver/workspace.hpp"
#include <hapanta/detail/probe.hpp>
#ifdef _WIN32
#include "common/console_encoding.hpp"
#endif

#include <iostream>
#include <memory>

using namespace hap;
namespace {
int usage(int code) {
    auto& out = code ? std::cerr : std::cout;
#ifdef _WIN32
    out << "Hapanta " HAPANTA_VERSION "  Windows x64 native compiler\n"
           "  hapanta lsp | dap\n"
           "  hapanta inspect FILE | inspect --batch SNAPSHOT | inspect --language | inspect --resources DIRECTORY\n"
           "  hapanta fmt [-w] [--] [FILE_OR_DIRECTORY ...]\n"
           "  hapanta lint [--help] [OPTIONS] [FILE_OR_DIRECTORY ...]\n"
           "  hapanta host | standard [std.family | std.module[.Member]] | standard --used FILE_OR_DIRECTORY\n"
           "  hapanta standard --bindings [std.family | std.module[.Member] | --used FILE_OR_DIRECTORY]\n"
           "  hapanta standard --packages [std.family | std.module[.Member] | hapanta/family[/package]]\n"
           "  hapanta standard --helpers [hapanta/family[/package]]\n"
           "  hapanta standard --modules [std.family[.module] | hapanta/family[/package]]\n"
           "  hapanta new --list | new STARTER DIRECTORY\n"
           "  hapanta workspace [DIRECTORY] [--json]\n"
           "  hapanta check|test|build|verify|clean [workspace.hap] [--plan] [--json]\n"
           "  hapanta build [workspace.hap] --list | [--target NAME]... [--allow-run]\n"
           "  Workspace options  --package NAME  --dependents  --profile NAME  --jobs N|auto\n"
           "                     --keep-going  --no-opt  --force (build or verify)\n"
           "  hapanta fetch [DIRECTORY] [--locked] [--offline | --github-auth] [--json]\n"
           "  hapanta inspect-library FILE.hlib [--json]\n"
           "  hapanta build DIRECTORY --library VERSION [-o NAME.hlib] [--force] [--json]\n"
           "  hapanta test | check | run | build | explain DIRECTORY [--peer DIRECTORY]\n"
           "  Project defaults for run, build and explain: --grant ROLE[=SETTING] overrides, --deny ROLE omits\n"
           "  hapanta db plan|migrate|backup DIRECTORY | restore DIRECTORY CHECKSUM\n"
           "  hapanta jobs inspect DIRECTORY | replay DIRECTORY KEY FENCE REASON\n"
           "  hapanta account add|remove|list DIRECTORY | approve DIRECTORY CODE\n"
           "  hapanta source std.module[.Member] [--native] [--path]\n"
           "  hapanta account list FILE | remove FILE USER | add FILE USER TENANT SUBJECT [RIGHT...]\n"
           "  hapanta run file.hap [--grant slot[=configuration]] [-- args...]\n"
           "  hapanta check file.hap | std.module\n"
           "  hapanta pack SOURCE -o App.hir [--id APP] [--app-version VERSION] [--source-map FILE.json]\n"
           "    [--project-roles] [--require ROLE] [--optional ROLE] [--resource NAME=FILE] [--notice FILE] [--sign-cert SHA256]\n"
           "  hapanta bundle App.hir -o App.exe [--sign-cert SHA256 | --allow-unsigned] [--force] [--deployment desktop|managed]\n"
           "  hapanta inspect-release App.hir [--json]\n"
           "  hapanta check|build|run|explain App.hir [--allow-unsigned] [--grant ROLE[=SETTING]]\n"
           "  hapanta kernels file.hap -o file.obj\n"
           "  hapanta build file.hap [-o file.exe] [--tests | --deployment desktop|managed]\n"
           "  hapanta run file.hap [-o file.exe] [-- arguments...]\n"
           "  hapanta test file.hap [-o file.exe] [--timings]\n"
           "  hapanta test FILE_OR_DIRECTORY --profile integration [--grant SLOT] [--timings] [-- ARGS...]\n"
           "    Runs Main in scratch with files, argv, stdout, stderr sink, timer and compiler spawn.\n"
           "  hapanta explain file.hap [--tests] [--ir-before] [--ir]\n"
           "All builds target this machine and CPU set. Diagnostic modes keep that restriction.\n"
           "Diagnostics  --scalar | --sse2 | --max256   --no-opt   --keep-temporaries   --gpu-trace | --gpu-probe   --version\n"
           "Options  --force   --verbose   --object file.obj\n"
           "Resources  --resource NAME=FILE   repeat to bundle files in Main's resources record\n"
           "Debugging  build --debug [--debug-map PATH]   run --debug\n";
#else
    out << "Hapanta " HAPANTA_VERSION "  " << hap::driver::target_name
        << " native compiler\n"
           "  hapanta host | --version\n"
           "  hapanta lsp | dap\n"
           "  hapanta lint [--help] [OPTIONS] [FILE_OR_DIRECTORY ...]\n"
           "  hapanta fmt [-w] [--] [FILE_OR_DIRECTORY ...]\n"
           "  hapanta check | test | run | build | explain FILE_OR_DIRECTORY\n"
           "  hapanta inspect FILE | inspect --batch SNAPSHOT | inspect --language | inspect --resources DIRECTORY\n"
           "  hapanta standard [--packages | --modules | --bindings | --helpers] [NAME]\n"
           "  hapanta source std.module[.Member] [--native] [--path]\n"
           "  hapanta new --list | new STARTER DIRECTORY\n"
           "  hapanta workspace [DIRECTORY] [--json]\n"
           "  hapanta check|test|build|verify|clean [workspace.hap] [--plan] [--json]\n"
           "  hapanta build [workspace.hap] --list | [--target NAME]... [--allow-run]\n"
           "  Workspace options  --package NAME  --dependents  --profile NAME  --jobs N|auto\n"
           "                     --keep-going  --no-opt  --force (build or verify)\n"
           "  hapanta build DIRECTORY --library VERSION [-o NAME.hlib] [--force] [--json]\n"
           "  hapanta inspect-library FILE.hlib [--json]\n"
           "  hapanta fetch [DIRECTORY] --offline [--locked] [--json]\n"
           "  hapanta db plan|migrate|backup DIRECTORY | restore DIRECTORY CHECKSUM\n"
           "  hapanta jobs inspect DIRECTORY | replay DIRECTORY KEY FENCE REASON\n"
           "  hapanta account add|remove|list DIRECTORY | approve DIRECTORY CODE\n"
           "  hapanta account list FILE | remove FILE USER | add FILE USER TENANT SUBJECT [RIGHT...]\n"
           "  hapanta pack SOURCE -o FILE.hir [--id APP] [--source-map FILE.json]\n"
           "  hapanta inspect-release FILE.hir [--json]\n"
           "  hapanta check|build|run|explain FILE.hir --allow-unsigned\n"
           "  hapanta kernels FILE -o FILE.o [--ir]\n"
           "  hapanta build FILE [-o PROGRAM] [--object FILE.o] [--force] [--tests]\n"
           "  hapanta build FILE --debug [--debug-map PATH] | run FILE --debug\n"
           "  hapanta test FILE_OR_DIRECTORY --profile integration [-- ARGS...]\n"
           "  hapanta run FILE [--grant SLOT] [--resource NAME=FILE] [-- ARGS...]\n"
           "  hapanta explain FILE [--tests] [--ir-before] [--ir]\n"
           "Diagnostics  --verbose  --scalar"
#ifndef __aarch64__
           " | --sse2 | --max256"
#endif
           "  --no-opt  --timings\n"
           "All builds target this machine and CPU set. Diagnostic modes keep that restriction.\n";
#endif
    return code;
}
} // namespace
#ifdef _WIN32
int wmain(int argc, wchar_t** argv) try {
    static const ConsoleEncoding encoding;
#else
int main(int argc, char** raw) try {
    // The existing command parser takes Unicode arguments. Convert
    // individual strings, preserving boundaries and literal punctuation.
    std::vector<std::wstring> values;
    std::vector<wchar_t*> pointers;
    values.reserve(argc);
    for (int i = 0; i < argc; ++i)
        pointers.push_back(values.emplace_back(std::filesystem::path(raw[i]).wstring()).data());
    auto** argv = pointers.data();
#endif
    if (argc < 2)
        return usage(2);
    const std::wstring_view initial(argv[1]);
    if (argc == 3 && std::wstring_view(argv[2]) == L"--version") {
        if (initial == L"lsp" || initial == L"dap")
            return driver::run_tool(initial, {L"--version"});
        if (initial == L"new" || initial == L"account") {
            std::cout << "Hapanta " HAPANTA_VERSION "\n";
            return 0;
        }
    }
    if (initial == L"fmt")
        return driver::run_tool(initial, {argv + 2, argv + argc});
    if (initial == L"pack" || initial == L"inspect-release")
        return driver::release_command(argc, argv);
    if (argc == 2 && (initial == L"lsp" || initial == L"dap"))
        return driver::run_tool(initial);
    if (initial == L"lint")
        return driver::run_tool(initial, {argv + 2, argv + argc});
#ifdef _WIN32
    if (initial == L"bundle")
        return driver::bundle_command(argc, argv);
#else
    if (initial == L"bundle")
        throw std::invalid_argument("this command is not yet available on this host");
#endif
    if (argc == 3 && initial == L"inspect" && std::wstring_view(argv[2]) == L"--language") {
        driver::write_language(std::cout);
        return std::cout ? 0 : 1;
    }
    if (argc == 3 && initial == L"inspect")
        return driver::inspect_source(argv[2]);
    if (argc == 4 && initial == L"inspect" && std::wstring_view(argv[2]) == L"--batch")
        return driver::inspect_batch(argv[3]);
    if (argc == 4 && initial == L"inspect" && std::wstring_view(argv[2]) == L"--resources")
        return driver::inspect_resources(argv[3]);
    if (std::wstring_view(argv[1]) == L"account" && argc > 2 && std::wstring_view(argv[2]) == L"approve")
        return driver::approve_project(argc, argv);
    if (auto handled = driver::libraries(argc, argv))
        return *handled;
    if (auto handled = driver::workspace_command(argc, argv))
        return *handled;
    driver::ProjectCommand project(argc, argv);
    if (!project.pointers.empty()) {
        argc = static_cast<int>(project.pointers.size());
        argv = project.pointers.data();
    }
    std::unique_ptr<driver::AccountCommand> accounts;
    if (std::wstring_view(argv[1]) == L"account") {
        accounts = std::make_unique<driver::AccountCommand>(argc, argv);
        argc = static_cast<int>(accounts->pointers.size());
        argv = accounts->pointers.data();
    }
    const std::wstring_view command(argv[1]);
    if (command == L"--help")
        return usage(0);
    if (command == L"--version" && argc == 2) {
#ifdef _WIN32
        std::cout << "Hapanta " HAPANTA_VERSION "  windows-x64 COFF\n";
#else
        std::cout << "Hapanta " HAPANTA_VERSION "  " << hap::driver::platform_id << '\n';
#endif
        return 0;
    }
    if (command == L"source" || command == L"standard")
        return driver::standard_command(argc, argv);
    if (command == L"host" && argc == 2) {
        host::report(host::inspect());
        return 0;
    }
    auto build = driver::parse_build(argc, argv);
    if (!build)
        return usage(2);
    return driver::build(std::move(*build), std::cout);
} catch (const std::exception& e) {
    std::cerr << "hapanta: " << e.what() << '\n';
    return 1;
}

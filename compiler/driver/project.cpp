#include "driver/project.hpp"
#include "workspace/project.hpp"
#include "common/development.hpp"
#include "driver/process.hpp"
#include "syntax/source.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <set>

namespace hap::driver {
namespace fs = std::filesystem;
using workspace::project;
using workspace::Project;
using Word = std::wstring_view;
namespace {
void require(bool ok, const char* why) {
    if (!ok)
        throw std::invalid_argument(why);
}
} // namespace
void require_local_project_path(const fs::path& path) {
#ifdef _WIN32
    auto attr = GetFileAttributesW(path.c_str());
    require(attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_REPARSE_POINT),
            "project paths cannot use links or junctions");
#else
    require(!fs::is_symlink(fs::symlink_status(path)), "project paths cannot use links");
#endif
}
namespace {
fs::path location(const fs::path& input) {
    auto root = fs::canonical(input);
    require(fs::is_regular_file(root / "package.hap"), "missing project package.hap");
    for (auto file :
         {"package.hap", "workspace.hap", "input", "state", "state/control", "state/accounts.json",
          "state/connection.haplocal", "state/data.hapdb", "state/backup.hapdb", "state/recovered.hapdb"})
        require_local_project_path(root / file);
    return root;
}
std::wstring listener(bool secured) {
    if (!secured)
        return L"gateway=http://127.0.0.1:0;announce=1";
#ifdef _WIN32
    wchar_t thumbprint[41]{};
    auto size = GetEnvironmentVariableW(L"HAPANTA_DEV_CERT", thumbprint, 41);
    if (size)
        require(size == 40 && Word(thumbprint).find_first_not_of(L"0123456789abcdefABCDEF") == Word::npos,
                "HAPANTA_DEV_CERT must be a Windows certificate thumbprint");
    return std::wstring(L"gateway=https://localhost:0;announce=1;cert=") +
           (size ? thumbprint : L"development");
#else
    const char* configured = std::getenv("HAPANTA_DEV_CERT");
    std::string_view selector = configured ? configured : "";
    if (selector.empty())
        return L"gateway=https://localhost:0;announce=1;cert=development";
    bool file = selector.front() == '/' && selector.find_first_of(";\r\n") == selector.npos;
    bool fingerprint = selector.size() == 40 &&
                       selector.find_first_not_of("0123456789abcdefABCDEF") == selector.npos;
    require(file || fingerprint, "HAPANTA_DEV_CERT must be an absolute PEM path or certificate thumbprint");
    return std::wstring(L"gateway=https://localhost:0;announce=1;cert=") +
           path_from_utf8(std::string(selector)).wstring();
#endif
}
std::wstring development_grant(const fs::path& root, const Project& info, const std::wstring& role) {
    if (role == L"gateway")
        return listener(info.has(L"identity"));
    if (role == L"database" || role == L"queue")
        return role + L"=" + (root / "state/data.hapdb").wstring();
    if (role == L"identity")
        return L"identity=development:" + (root / "state/accounts.json").wstring();
    if (role == L"sink" && info.has(L"stdout"))
        return L"sink=stderr";
    if (role == L"files")
        return info.files.empty() ? L"files=read:" + (root / "input").wstring() : L"files=" + info.files;
    if (role == L"exchange")
        throw std::invalid_argument("the exchange slot needs --peer PROJECT or --grant exchange=ORIGIN");
    require(role == L"window" || role == L"terminal" || role == L"argv" || role == L"stdout" || role == L"sink" ||
                role == L"logger" || role == L"clock" || role == L"timer" || role == L"system" ||
                role == L"analysis" || role == L"debug",
            "role needs an explicit --grant");
    return role;
}
} // namespace
int approve_project(int argc, wchar_t** argv) {
    require(argc == 5, "usage: hapanta account approve DIRECTORY CODE");
    auto root = location(argv[3]);
    require(project(root).has(L"identity"), "this project has no account profile");
    auto connection = development::read(root / "state" / "connection.haplocal");
    auto code = utf8(fs::path(argv[4]));
    development::approve(connection.instance, code);
    std::cout << "Approved one sign-in for https://" << connection.authority
              << ". Return to that page and press Sign in.\n";
    return 0;
}
ProjectCommand::ProjectCommand(int argc, wchar_t** argv, workspace::Query* sources) {
    Word command = argv[1];
    if (command == L"new")
        starter(argc, argv);
    else if (command == L"account" || command == L"db" || command == L"jobs") {
        if (command == L"account" && (argc < 4 || !fs::is_directory(argv[3])))
            return;
        manage(argc, argv);
    } else if (argc >= 3 &&
               (command == L"check" || command == L"test" || command == L"build" || command == L"run" ||
                command == L"explain") &&
               fs::is_directory(argv[2]))
        application(argc, argv, sources);
    for (auto& arg : args)
        pointers.push_back(arg.data());
}
void ProjectCommand::application(int argc, wchar_t** argv, workspace::Query* sources) {
    auto root = location(argv[2]);
    auto info = project(root, true, sources);
    Word command = argv[1];
    bool tests = command == L"test";
    std::set<std::wstring> overrides, denied;
    std::wstring database, queue;
    std::vector<std::wstring> tail;
    auto stop = argc;
    for (int i = 3; i < argc; ++i) {
        Word option = argv[i];
        if (option == L"--") {
            stop = i;
            break;
        }
        if (option == L"--tests")
            tests = true;
        if (option == L"--deny") {
            require(++i < argc && info.has(argv[i]), "--deny needs a role from the development profile");
            require(denied.insert(argv[i]).second, "duplicate --deny role");
            continue;
        }
        if (option == L"--peer") {
            require(++i < argc && info.has(L"exchange"), "expected --peer PROJECT");
            auto peer = location(argv[i]);
            auto target = project(peer);
            require(target.has(L"identity") && target.has(L"gateway"), "peer needs a protected gateway");
            overrides.insert(L"exchange");
            tail.insert(tail.end(), {L"--grant", L"exchange=project:" +
                                                     (peer / "state" / "connection.haplocal").wstring()});
            continue;
        }
        tail.emplace_back(option);
        if (option == L"--grant" || option == L"--resource" || option == L"-o" || option == L"--object" ||
            option == L"--debug-map") {
            require(++i < argc, "missing option value");
            tail.emplace_back(argv[i]);
            if (option == L"--grant") {
                const auto eq = tail.back().find('=');
                auto name = tail.back().substr(0, eq);
                overrides.insert(name);
                if (name == L"database" || name == L"queue") {
                    require(eq != std::wstring::npos && eq + 1 < tail.back().size(),
                            "missing storage address");
                    (name == L"database" ? database : queue) = tail.back().substr(eq + 1);
                }
            }
        }
    }
    require(denied.empty() || (!tests && command != L"check"),
            "--deny applies to run, build or explain with a development profile");
    for (const auto& role : denied) {
        require(!overrides.contains(role), "cannot both supply and deny the same role");
        overrides.insert(role);
    }
    auto& module = tests ? info.tests : info.entry;
    require(!module.empty(),
            "this package has no application entry. Use check, test or build DIRECTORY --library VERSION");
    auto source = root / (module + L".hap");
    require_local_project_path(source);
    require(fs::is_regular_file(source), "missing project entry or test module");
    args = {argv[0], argv[1], source.wstring()};
    if (!tests && command != L"check") {
        for (const auto& [key, file] : info.resources)
            args.insert(args.end(), {L"--resource", path_from_utf8(key).wstring() + L"=" + file.wstring()});
        // A declared outbox is written by the database transaction.
        // Overriding one of the two ports must move the pair together.
        if (info.transactional_queue && (!database.empty() || !queue.empty())) {
            if (database.starts_with(L"sql:"))
                database.erase(0, 4);
            require(database.empty() || queue.empty() || database == queue,
                    "the transactional queue and database must use the same storage address");
            auto address = database.empty() ? queue : database;
            require(!address.empty() && address != L":memory:",
                    "the transactional queue requires shared storage");
            for (auto role : {L"database", L"queue"})
                if (overrides.insert(role).second)
                    args.insert(args.end(), {L"--grant", role + std::wstring(L"=") + address});
        }
        for (auto& role : info.grants)
            if (!overrides.contains(role))
                args.insert(args.end(), {L"--grant", development_grant(root, info, role)});
        if (command == L"run" && info.has(L"gateway") && !overrides.contains(L"gateway")) {
            std::cerr << "Development profile. Press Ctrl+C to stop.\n";
            if (info.has(L"identity"))
                std::cerr << "Open /_hapanta/sign-in on the printed origin to sign in.\n";
        }
    }
    args.insert(args.end(), tail.begin(), tail.end());
    for (int i = stop; i < argc; ++i)
        args.emplace_back(argv[i]);
}
void ProjectCommand::manage(int argc, wchar_t** argv) {
    require(argc >= 4, "expected an operation and project directory");
    auto root = location(argv[3]);
    auto info = project(root);
    Word command = argv[1], action = argv[2];
    auto state = root / "state";
    if (command == L"account") {
        require(info.has(L"identity"), "this project has no account profile");
        if (action == L"add" && !fs::exists(state))
            fs::create_directory(state);
        args = {argv[0], argv[1], argv[2], (state / "accounts.json").wstring()};
        if (argc == 4 && (action == L"add" || action == L"remove")) {
            args.emplace_back(L"@current");
            if (action == L"add") {
                args.insert(args.end(), {L"demo", L"developer"});
                args.insert(args.end(), info.rights.begin(), info.rights.end());
            }
        } else
            for (int i = 4; i < argc; ++i)
                args.emplace_back(argv[i]);
        return;
    }
    auto address = (state / "data.hapdb").wstring();
    if (command == L"jobs") {
        require(info.has(L"queue"), "this project has no queue");
        require((argc == 4 && action == L"inspect") || (argc == 7 && action == L"replay"),
                "usage: hapanta jobs inspect DIR | replay DIR KEY FENCE REASON");
        require_local_project_path(root / "jobs.hap");
        args = {argv[0], L"run",     (root / "jobs.hap").wstring(), L"--grant",
                L"argv", L"--grant", L"operator=" + address,        L"--",
                argv[2]};
        for (int i = 4; i < argc; ++i)
            args.emplace_back(argv[i]);
        return;
    }
    require(info.has(L"database") || info.has(L"queue"), "this project has no database");
    require((argc == 4 && (action == L"plan" || action == L"migrate" || action == L"backup")) ||
                (argc == 5 && action == L"restore"),
            "usage: hapanta db plan|migrate|backup DIR | restore DIR CHECKSUM");
    require_local_project_path(root / "change.hap");
    auto control = state / "control";
    if (action == L"plan")
        fs::create_directories(control);
    require(fs::is_directory(control), "run hapanta db plan first");
    auto files = action == L"plan" || action == L"backup" ? L"rw:" : L"read:";
    args = {argv[0],
            L"run",
            (root / "change.hap").wstring(),
            L"--grant",
            L"argv",
            L"--grant",
            L"migrate=" + address,
            L"--grant",
            std::wstring(L"files=") + files + control.wstring()};
    auto snapshot = (state / "backup.hapdb").wstring();
    if (action == L"backup")
        args.insert(args.end(), {L"--grant", L"snapshot=" + snapshot});
    if (action == L"restore") {
        Word digest = argv[4];
        require(digest.size() == 64 && digest.find_first_not_of(L"0123456789abcdef") == digest.npos,
                "pass the exact checksum printed at backup time");
        args.insert(args.end(), {L"--grant", L"snapshot=trusted:" + std::wstring(digest) + L":" + snapshot,
                                 L"--grant", L"recovery=" + (state / "recovered.hapdb").wstring()});
    }
    args.insert(args.end(), {L"--", argv[2]});
}
} // namespace hap::driver

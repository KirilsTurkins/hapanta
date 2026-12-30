#include "driver/account.hpp"
#include "common/development.hpp"
#include "driver/process.hpp"
#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <sddl.h>
#pragma comment(lib, "advapi32.lib")
#else
#include <fcntl.h>
#include <pwd.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
namespace hap::driver {
namespace fs = std::filesystem;
namespace {
std::wstring local_sid(std::wstring name) {
#ifdef _WIN32
    wchar_t host[MAX_COMPUTERNAME_LENGTH + 1]{};
    DWORD n = MAX_COMPUTERNAME_LENGTH + 1;
    if (name.empty() || name.size() > 256 || name.find_first_of(L"/\\@") != name.npos ||
        !GetComputerNameW(host, &n))
        throw std::invalid_argument("expected local Windows account name");
    name = std::wstring(host) + L"\\" + name;
    SID_NAME_USE kind{};
    alignas(SID) unsigned char storage[SECURITY_MAX_SID_SIZE]{};
    wchar_t domain[256]{};
    DWORD length = sizeof(storage), available = 256;
    LPWSTR raw{};
    if (!LookupAccountNameW(nullptr, name.c_str(), storage, &length, domain, &available, &kind) ||
        kind != SidTypeUser || _wcsicmp(domain, host) != 0 || !ConvertSidToStringSidW(storage, &raw))
        throw std::invalid_argument("unknown local Windows user");
    std::wstring sid(raw);
    LocalFree(raw);
    return sid;
#else
    if (name.empty() || name.size() > 256 || name.find_first_of(L"/\\@") != name.npos)
        throw std::invalid_argument("expected local account name");
    std::vector<char> storage(16384);
    passwd entry{}, *result = nullptr;
    auto login = fs::path(name).native();
    int code;
    while ((code = getpwnam_r(login.c_str(), &entry, storage.data(), storage.size(), &result)) == ERANGE &&
           storage.size() < (1u << 20))
        storage.resize(storage.size() * 2);
    if (code || !result)
        throw std::invalid_argument("unknown local user");
    return L"uid:" + std::to_wstring(entry.pw_uid);
#endif
}
} // namespace
AccountCommand::AccountCommand(int argc, wchar_t** argv) {
    auto action = argc > 2 ? std::wstring(argv[2]) : L"";
    if (!((action == L"list" && argc == 4) || (action == L"remove" && argc == 5) ||
          (action == L"add" && argc >= 7)))
        throw std::invalid_argument(
            "usage: hapanta account list FILE | remove FILE USER | add FILE USER TENANT SUBJECT [RIGHT...]");
    auto path = fs::absolute(argv[3]).lexically_normal();
    auto parent = fs::canonical(path.parent_path());
    if (path.extension() != L".json")
        throw std::invalid_argument("expected a .json account profile");
    std::wstring sid;
    if (action != L"list")
        sid = std::wstring_view(argv[4]) == L"@current" ? development::current_sid() : local_sid(argv[4]);
    for (int i = 5; i < argc; ++i) {
        std::wstring_view field = argv[i];
        if (field.empty() || field.size() > 512 || field.find_first_of(L"\r\n\t") != field.npos)
            throw std::invalid_argument("empty, multiline or oversized account field");
    }
    // Serialize local edits, including the first publication of a new profile.
#ifdef _WIN32
    // The side file has no contents and is removed when its sole handle closes.
    auto name = path.wstring() + L".lock";
    HANDLE handle = CreateFileW(name.c_str(), DELETE, 0, nullptr, CREATE_NEW,
                                FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        throw std::runtime_error("profile busy or unavailable");
    lock.reset(handle);
#else
    // Keep an empty, private lock file. Removing the name while another
    // editor has it open can create two independent locks on different inodes.
    auto name = path.native() + ".lock";
    int descriptor = ::open(name.c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0600);
    if (descriptor < 0)
        throw std::runtime_error("profile busy or unavailable");
    lock.reset(new int(descriptor));
    struct stat status{};
    if (fstat(descriptor, &status) || !S_ISREG(status.st_mode) || status.st_nlink != 1 ||
        status.st_uid != geteuid() || (status.st_mode & 0077) || flock(descriptor, LOCK_EX | LOCK_NB))
        throw std::runtime_error("profile busy or unavailable");
    if (fs::is_symlink(fs::symlink_status(path)))
        throw std::invalid_argument("invalid account profile");
#endif
    bool exists = fs::exists(path);
    if (!exists && action != L"add")
        throw std::invalid_argument("missing account profile");
    if (exists && (!fs::is_regular_file(path) || fs::is_symlink(path) || fs::file_size(path) > (1u << 20)))
        throw std::invalid_argument("invalid account profile");
    args = {argv[0],
            L"run",
            (tools() / L"tools" / L"accounts" / L"main.hap").wstring(),
            L"--grant",
            L"argv",
            L"--grant",
            L"files=rw:" + parent.wstring(),
            L"--",
            action,
            path.filename().wstring(),
            exists ? L"existing" : L"new"};
    if (!sid.empty())
        args.push_back(sid);
    for (int i = 5; i < argc; ++i)
        args.emplace_back(argv[i]);
    for (auto& arg : args)
        pointers.push_back(arg.data());
}
void AccountCommand::Release::operator()(void* h) const {
#ifdef _WIN32
    CloseHandle(h);
#else
    auto fd = static_cast<int*>(h);
    ::close(*fd);
    delete fd;
#endif
}
} // namespace hap::driver

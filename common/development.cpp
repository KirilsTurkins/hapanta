#include "common/development_wire.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <sddl.h>

#include <stdexcept>
#pragma comment(lib, "advapi32.lib")

namespace hap::development {
namespace {
using namespace wire;
Handle checked(HANDLE h, const char* error) {
    require(h && h != INVALID_HANDLE_VALUE, error);
    return Handle(h, [](void* value) { CloseHandle(value); });
}
std::wstring name(const std::string& instance, const std::string& code) {
    wire::pair(instance, code);
    return L"Local\\Hapanta." + std::wstring(instance.begin(), instance.end()) + L"." +
           std::wstring(code.begin(), code.end());
}
} // namespace

std::wstring current_sid() {
    HANDLE process{};
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &process))
        throw std::invalid_argument("cannot resolve the current Windows identity");
    DWORD size{};
    alignas(TOKEN_USER) unsigned char storage[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE]{};
    auto ok = GetTokenInformation(process, TokenUser, storage, sizeof(storage), &size);
    CloseHandle(process);
    LPWSTR raw{};
    if (!ok || !ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(storage)->User.Sid, &raw))
        throw std::invalid_argument("cannot resolve the current Windows identity");
    std::wstring sid(raw);
    LocalFree(raw);
    return sid;
}

// Only a public origin, a per-listener namespace and a public certificate.
// The listener holds the sole writer until all workers have stopped.
Handle publish(const std::filesystem::path& file, const Connection& info) {
    auto data = wire::encode(info);
    auto writer =
        checked(CreateFileW(file.c_str(), GENERIC_WRITE | DELETE, FILE_SHARE_READ, nullptr, CREATE_NEW,
                            FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr),
                "development state is unavailable or the project is already running");
    DWORD n{};
    require(WriteFile(writer.get(), data.data(), static_cast<DWORD>(data.size()), &n, nullptr) &&
                n == data.size(),
            "cannot publish project connection");
    return writer;
}
Connection read(const std::filesystem::path& file) {
    auto reader = checked(CreateFileW(file.c_str(), GENERIC_READ,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                      OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr),
                          "start the peer project first");
    BY_HANDLE_FILE_INFORMATION stat{};
    require(GetFileType(reader.get()) == FILE_TYPE_DISK && GetFileInformationByHandle(reader.get(), &stat) &&
                !(stat.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) &&
                stat.nNumberOfLinks == 1 && !stat.nFileSizeHigh && stat.nFileSizeLow <= limit,
            "invalid project connection file");
    std::string data(stat.nFileSizeLow, '\0');
    DWORD n{};
    require(ReadFile(reader.get(), data.data(), stat.nFileSizeLow, &n, nullptr) && n == data.size(),
            "failed to read the project connection");
    return wire::decode(data);
}

// Kernel access checks bind approvals to the user running the local
// listener. The exact code must also match a pending browser or peer request.
Handle challenge(const std::string& instance, const std::string& code) {
    auto object = name(instance, code);
    auto acl = L"D:P(A;;GA;;;" + current_sid() + L")";
    PSECURITY_DESCRIPTOR raw{};
    require(ConvertStringSecurityDescriptorToSecurityDescriptorW(acl.c_str(), SDDL_REVISION_1, &raw, nullptr),
            "cannot restrict development approvals");
    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), raw, FALSE};
    auto h = CreateEventW(&security, FALSE, FALSE, object.c_str());
    auto error = GetLastError();
    LocalFree(raw);
    auto handle = checked(h, "cannot issue a development approval");
    require(error != ERROR_ALREADY_EXISTS, "approval collision");
    return handle;
}
void approve(const std::string& instance, const std::string& code) {
    auto object = name(instance, code);
    auto signal =
        checked(OpenEventW(EVENT_MODIFY_STATE, FALSE, object.c_str()), "no matching local sign-in request");
    require(SetEvent(signal.get()) != FALSE, "cannot approve local sign-in");
}
bool approved(const Handle& handle) {
    return WaitForSingleObject(handle.get(), 0) == WAIT_OBJECT_0;
}
} // namespace hap::development

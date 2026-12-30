#include "artifact/bytes.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>

#include <atomic>
#include <system_error>

namespace hap::artifact {
namespace {
[[noreturn]] void error(const char* operation) {
    throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), operation);
}
struct File {
    HANDLE value;
    explicit File(HANDLE h) : value(h) {}
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    void close() {
        if (value != INVALID_HANDLE_VALUE) {
            CloseHandle(value);
            value = INVALID_HANDLE_VALUE;
        }
    }
    ~File() {
        close();
    }
};
} // namespace

View resource(uint16_t id) {
    const auto module = GetModuleHandleW(nullptr);
    const auto info = FindResourceW(module, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
    const auto handle = info ? LoadResource(module, info) : nullptr;
    auto* data = handle ? static_cast<const uint8_t*>(LockResource(handle)) : nullptr;
    if (!data)
        throw std::runtime_error("missing compiler resource " + std::to_string(id));
    return {data, SizeofResource(module, info)};
}

Digest sha256(View bytes) {
    Digest digest{};
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, const_cast<PUCHAR>(bytes.data()),
                   narrow(bytes.size()), digest.data(), static_cast<ULONG>(digest.size())) < 0)
        throw std::runtime_error("cannot compute artifact digest");
    return digest;
}

// Size, verify and decode one immutable snapshot. The handle denies
// writes and replacement until the entire bounded read has completed.
Bytes read(const std::filesystem::path& path, size_t limit) {
    File input(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (input.value == INVALID_HANDLE_VALUE)
        error("cannot open artifact");
    LARGE_INTEGER size{};
    if (GetFileType(input.value) != FILE_TYPE_DISK || !GetFileSizeEx(input.value, &size) ||
        size.QuadPart < 0 || uint64_t(size.QuadPart) > limit)
        throw std::invalid_argument("expected a bounded artifact file");
    Bytes out(static_cast<size_t>(size.QuadPart));
    DWORD got = 0;
    if (!ReadFile(input.value, out.data(), narrow(out.size()), &got, nullptr) || got != out.size())
        error("cannot read complete artifact");
    return out;
}

void stage(const std::filesystem::path& path, View content) {
    File file(
        CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (file.value == INVALID_HANDLE_VALUE)
        error("cannot create staged artifact");
    try {
        DWORD wrote = 0;
        if (!WriteFile(file.value, content.data(), narrow(content.size()), &wrote, nullptr))
            error("cannot write staged artifact");
        if (wrote != content.size())
            throw std::runtime_error("incomplete staged artifact");
        if (!FlushFileBuffers(file.value))
            error("cannot flush staged artifact");
    } catch (...) {
        file.close();
        DeleteFileW(path.c_str());
        throw;
    }
}

void publish(const std::filesystem::path& path, View content, bool replace) {
    static std::atomic_uint sequence{};
    auto pending = path;
    pending += L".partial-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(++sequence);
    stage(pending, content);
    if (!MoveFileExW(pending.c_str(), path.c_str(),
                     (replace ? MOVEFILE_REPLACE_EXISTING : 0) | MOVEFILE_WRITE_THROUGH)) {
        const auto result = GetLastError();
        DeleteFileW(pending.c_str());
        throw std::system_error(static_cast<int>(result), std::system_category(), "cannot publish artifact");
    }
}
} // namespace hap::artifact

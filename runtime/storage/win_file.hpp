#pragma once
#include "standard/desktop/windows.hpp"
#include <filesystem>
namespace hap::rt::lib::db::local::io {
using Handle = HANDLE;
inline std::filesystem::path path(const std::string& value) {
    return wide(value);
}
inline void seek(HANDLE file, uint64_t offset) {
    check(offset < limit, "limit");
    LARGE_INTEGER at{};
    at.QuadPart = static_cast<LONGLONG>(offset);
    check(SetFilePointerEx(file, at, nullptr, FILE_BEGIN) != 0, "unavailable");
}
inline uint64_t length(HANDLE file) {
    LARGE_INTEGER size{};
    check(GetFileSizeEx(file, &size) && size.QuadPart >= 0, "unavailable");
    return static_cast<uint64_t>(size.QuadPart);
}
inline std::string block(HANDLE file, uint64_t offset, size_t count) {
    check(count <= max_frame, "limit");
    seek(file, offset);
    DWORD actual{};
    std::string data(count, 0);
    check(ReadFile(file, data.data(), static_cast<DWORD>(count), &actual, nullptr) && actual == count,
          "readFailed");
    return data;
}
inline void write(HANDLE file, uint64_t offset, std::string_view data) {
    seek(file, offset);
    DWORD actual{};
    check(WriteFile(file, data.data(), static_cast<DWORD>(data.size()), &actual, nullptr) &&
              actual == data.size(),
          "writeFailed");
}
inline void flush(HANDLE file) {
    check(FlushFileBuffers(file) != 0, "writeFailed");
}
struct Database : NativeHandle {
    OVERLAPPED range{};
    bool fresh = false;
    explicit Database(const std::string& path, bool create) {
        range.OffsetHigh = static_cast<DWORD>(limit >> 32);
        auto filename = wide(path);
        auto handle =
            CreateFileW(filename.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                        nullptr, create ? OPEN_ALWAYS : OPEN_EXISTING,
                        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        auto error = GetLastError();
        value = handle;
        check(bool(*this), "unavailable");
        BY_HANDLE_FILE_INFORMATION attributes{};
        check(
            GetFileInformationByHandle(handle, &attributes) &&
                !(attributes.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) &&
                GetFileType(handle) == FILE_TYPE_DISK,
            "denied");
        fresh = create && error != ERROR_ALREADY_EXISTS;
    }
    bool acquire(bool exclusive) {
        DWORD flags = LOCKFILE_FAIL_IMMEDIATELY | (exclusive ? LOCKFILE_EXCLUSIVE_LOCK : 0u);
        if (LockFileEx(value, flags, 0, 1, 0, &range))
            return true;
        check(GetLastError() == ERROR_LOCK_VIOLATION, "unavailable");
        return false;
    }
    void release() noexcept {
        if (!UnlockFileEx(value, 0, 1, 0, &range))
            close();
    }
    void initialize() {}
};
class Snapshot final : public NativeHandle {
    void disposition(bool temporary) {
        FILE_DISPOSITION_INFO info{};
        info.DeleteFile = temporary ? TRUE : FALSE;
        check(SetFileInformationByHandle(value, FileDispositionInfo, &info, sizeof(info)) != 0,
              "backupFailed");
    }

  public:
    explicit Snapshot(const std::string& path)
        : NativeHandle(CreateFileW(wide(path).c_str(), GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW,
                                   FILE_ATTRIBUTE_NORMAL, nullptr)) {
        check(bool(*this), "backupFailed");
        disposition(true);
    }
    void publish() {
        flush(value);
        disposition(false);
        check(close(), "backupFailed");
    }
};
} // namespace hap::rt::lib::db::local::io

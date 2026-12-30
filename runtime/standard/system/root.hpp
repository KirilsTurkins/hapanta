#pragma once
#include "standard/data/library.hpp"
#include "standard/data/scope.hpp"
#include <mutex>
#include "standard/system/path.hpp"
#include "standard/system/file_transfer.hpp"
#include "standard/desktop/windows.hpp"
#include <winternl.h>
#include <array>
#include <bcrypt.h>
#pragma comment(lib, "ntdll.lib")
#pragma comment(lib, "bcrypt.lib")

extern "C" NTSYSAPI NTSTATUS NTAPI NtSetInformationFile(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG,
                                                        FILE_INFORMATION_CLASS);

namespace hap::rt::lib::rooted {
constexpr DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE;
constexpr DWORD directory = FILE_READ_ATTRIBUTES | FILE_LIST_DIRECTORY | FILE_TRAVERSE | SYNCHRONIZE;
struct Root final : Opaque, FileAccess {
    NativeHandle handle;
    std::wstring selected;

    std::mutex listing;
};
inline std::wstring random_leaf(std::wstring name) {
    std::array<unsigned char, 16> salt{};
    if (BCryptGenRandom(nullptr, salt.data(), static_cast<ULONG>(salt.size()),
                        BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
        return {};
    for (auto v : salt) {
        name += L"0123456789abcdef"[v >> 4];
        name += L"0123456789abcdef"[v & 15];
    }
    return name;
}
inline bool safe_name(std::wstring_view name) {
    return !name.empty() && name.size() <= 255 && name.back() != '.' && name.back() != ' ' &&
           name.find_first_of(L"\\/:?*\"<>|") == name.npos &&
           std::ranges::none_of(name, [](wchar_t x) { return x < 32; });
}
// A single validated component, relative to a retained parent handle.
// Opening the link itself prevents a mount or symlink traversal. No
// directory in this chain is shared for delete/rename.
inline NativeHandle child(HANDLE parent, const std::wstring& name, ACCESS_MASK access, ULONG flags = 0,
                          bool create = false) {
    if (!safe_name(name))
        return {};
    UNICODE_STRING leaf{};
    leaf.Buffer = const_cast<PWSTR>(name.c_str());
    leaf.Length = leaf.MaximumLength = static_cast<USHORT>(name.size() * sizeof(wchar_t));
    OBJECT_ATTRIBUTES attr{};
    attr.Length = sizeof(attr);
    attr.RootDirectory = parent;
    attr.ObjectName = &leaf;
    attr.Attributes = OBJ_CASE_INSENSITIVE;
    IO_STATUS_BLOCK status{};
    HANDLE h{};
    auto rc = NtCreateFile(&h, access | SYNCHRONIZE | FILE_READ_ATTRIBUTES, &attr, &status, nullptr,
                           FILE_ATTRIBUTE_NORMAL, create ? 0u : share, create ? FILE_CREATE : FILE_OPEN,
                           flags | FILE_OPEN_REPARSE_POINT | FILE_SYNCHRONOUS_IO_NONALERT, nullptr, 0);
    return rc < 0 ? NativeHandle{} : NativeHandle(h);
}
inline DWORD attributes(HANDLE h) {
    FILE_ATTRIBUTE_TAG_INFO info{};
    return GetFileInformationByHandleEx(h, FileAttributeTagInfo, &info, sizeof(info))
               ? info.FileAttributes
               : INVALID_FILE_ATTRIBUTES;
}
inline bool ordinary(HANDLE h) {
    return (attributes(h) & FILE_ATTRIBUTE_REPARSE_POINT) == 0;
}
struct Location {
    std::vector<NativeHandle> parents;
    HANDLE parent;
    std::wstring leaf;
    explicit Location(Root& root, const V& path) : parent(root.handle.value) {
        if (!root.selected.empty()) {
            if (path.kind == Kind::unit)
                leaf = root.selected;
            else
                parent = nullptr;
            return;
        }
        if (path.kind == Kind::unit)
            return;
        auto parts = path_parts(path);
        for (size_t i = 0; i + 1 < parts.size(); ++i) {
            auto sub = child(parent, wide(parts[i]), directory, FILE_DIRECTORY_FILE);
            if (!sub || !ordinary(sub.value)) {
                parent = nullptr;
                return;
            }
            parent = sub.value;
            parents.push_back(std::move(sub));
        }
        leaf = wide(parts.back());
        if (!safe_name(leaf))
            parent = nullptr;
    }
};
inline V diagnostic(std::string op) {
    return tag(std::move(op), text("unavailable"));
}
inline bool rename_entry(HANDLE file, HANDLE parent, const std::wstring& name, bool replace,
                         bool link = false) {
    auto n = static_cast<DWORD>(name.size() * sizeof(wchar_t));
    std::vector<unsigned char> data(sizeof(FILE_RENAME_INFO) + n);
    auto info = reinterpret_cast<FILE_RENAME_INFO*>(data.data());
    info->ReplaceIfExists = replace;
    info->RootDirectory = parent;
    info->FileNameLength = n;
    std::memcpy(info->FileName, name.data(), n);
    // Win32's SetFileInformationByHandle normalizes the target to an
    // absolute DOS path. Preserve the directory handle all the way
    // through FileRenameInformation in the native API.
    // FileLinkInformation has the same layout as FileRenameInformation.
    auto operation = static_cast<FILE_INFORMATION_CLASS>(link ? 11 : 10);
    IO_STATUS_BLOCK status{};
    return NtSetInformationFile(file, &status, info, static_cast<ULONG>(data.size()), operation) >= 0;
}
} // namespace hap::rt::lib::rooted

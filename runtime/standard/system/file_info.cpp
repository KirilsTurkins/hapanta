#include "standard/data/providers.hpp"
#include "standard/system/root.hpp"
#include <sddl.h>
#include <winioctl.h>
#pragma comment(lib, "advapi32.lib")

extern "C" NTSYSAPI NTSTATUS NTAPI NtQueryVolumeInformationFile(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, ULONG);
extern "C" NTSYSAPI NTSTATUS NTAPI NtQueryEaFile(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, BOOLEAN, PVOID, ULONG, PULONG, BOOLEAN);
extern "C" NTSYSAPI NTSTATUS NTAPI NtSetEaFile(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG);

namespace hap::rt::lib {
using namespace rooted;
namespace {
// Retain all ancestors until the handle-based query completes.
struct Target {
    std::shared_ptr<Root> root;
    Location where;
    NativeHandle file;
    Target(const V& grant, const V& path, ACCESS_MASK access) :
        root(handle<Root>(grant)), where(*root, path) {
        if (root->read && where.parent && !where.leaf.empty())
            file = child(where.parent, where.leaf, access);
    }
    bool regular() const { return file && ordinary(file.value); }
    bool writable() const {
        FILE_STANDARD_INFO info{};
        return root->manage && regular() &&
               GetFileInformationByHandleEx(file.value, FileStandardInfo, &info, sizeof(info)) &&
               !info.Directory && info.NumberOfLinks == 1;
    }
};
std::wstring final_name(HANDLE file) {
    std::wstring name(32768, L'\0');
    DWORD n = GetFinalPathNameByHandleW(file, name.data(), static_cast<DWORD>(name.size()), VOLUME_NAME_NT);
    if (!n || n >= name.size())
        return {};
    name.resize(n);
    return name;
}
} // namespace
HAP_STD(input,Identity) {
    Target t(a, b, FILE_READ_ATTRIBUTES);
    FILE_ID_INFO id{};
    FILE_STANDARD_INFO info{};
    if (!t.regular() || !GetFileInformationByHandleEx(t.file.value, FileIdInfo, &id, sizeof(id)) ||
        !GetFileInformationByHandleEx(t.file.value, FileStandardInfo, &info, sizeof(info)))
        return diagnostic("inspectFailed");
    return tag("identity", record({{"volume", natural(id.VolumeSerialNumber)},
        {"id", bytes({reinterpret_cast<const char*>(id.FileId.Identifier), sizeof(id.FileId.Identifier)})},
        {"links", natural(info.NumberOfLinks)}, {"allocated", integer(info.AllocationSize.QuadPart)},
        {"sparse", flag((attributes(t.file.value) & FILE_ATTRIBUTE_SPARSE_FILE) != 0)}}));
}
HAP_STD(input,Canonical) {
    Target t(a, b, FILE_READ_ATTRIBUTES);
    if (!t.regular() || !t.root->selected.empty())
        return diagnostic("inspectFailed");
    auto prefix = final_name(t.root->handle.value), name = final_name(t.file.value);
    if (prefix.empty())
        return diagnostic("inspectFailed");
    if (prefix.back() != L'\\')
        prefix += L'\\';
    if (!name.starts_with(prefix))
        return diagnostic("inspectFailed");
    name.erase(0, prefix.size());
    std::replace(name.begin(), name.end(), L'\\', L'/');
    return tag("canonical", text(narrow(name)));
}
HAP_STD(input,Capacity) {
    auto root = handle<Root>(a);
    // FileFsFullSizeInformation uses allocation units and accounts for quotas.
    struct { LARGE_INTEGER total, available, free; ULONG sectors, bytes; } size{};
    IO_STATUS_BLOCK status{};
    if (!root->read || !root->selected.empty() ||
        NtQueryVolumeInformationFile(root->handle.value, &status, &size, sizeof(size), 7) < 0)
        return outcome("unavailable");
    return tag("units", record({{"total", integer(size.total.QuadPart)}, {"available", integer(size.available.QuadPart)},
        {"free", integer(size.free.QuadPart)}, {"bytes", natural(uint64_t(size.sectors) * size.bytes)}}));
}
HAP_STD(input,Security) {
    Target t(a, b, READ_CONTROL);
    constexpr DWORD fields = OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION;
    DWORD size{};
    if (!t.regular())
        return outcome("unavailable");
    GetKernelObjectSecurity(t.file.value, fields, nullptr, 0, &size);
    if (!size || size > 262144)
        return outcome("unavailable");
    std::vector<unsigned char> data(size);
    LPWSTR raw{};
    if (!GetKernelObjectSecurity(t.file.value, fields, data.data(), size, &size) ||
        !ConvertSecurityDescriptorToStringSecurityDescriptorW(data.data(), SDDL_REVISION_1, fields, &raw, nullptr))
        return outcome("unavailable");
    std::unique_ptr<wchar_t, decltype(&LocalFree)> held(raw, LocalFree);
    return tag("sddl", text(narrow(raw)));
}
HAP_STD(input,Access) {
    bool write = truth(field(b, "write"));
    Target t(a, field(b, "path"), write ? FILE_WRITE_DATA : FILE_READ_DATA);
    return tag("allowed", flag(write ? t.writable() : t.regular()));
}
HAP_STD(output,HardLink) {
    Target t(a, field(b, "from"), DELETE);
    Location to(*t.root, field(b, "to"));
    if (!t.writable() || !to.parent || to.leaf.empty() ||
        !rename_entry(t.file.value, to.parent, to.leaf, false, true))
        return diagnostic("linkFailed");
    return outcome("linked");
}
// Set a relative symlink on an exclusively created handle. A path-based
// CreateSymbolicLink would re-resolve ancestors outside the pinned directory.
HAP_STD(output,SymbolicLink) {
    auto root = handle<Root>(a);
    Location path(*root, field(b, "path"));
    auto name = wide(string(field(b, "target")));
    if (!root->manage || !path.parent || path.leaf.empty() || !safe_name(name) || name.size() > 255)
        return diagnostic("linkFailed");
    struct Link {
        DWORD tag;
        WORD length, reserved, start, size, printed, printSize;
        DWORD flags;
        wchar_t target[510];
    } info{};
    auto n = static_cast<WORD>(name.size() * sizeof(wchar_t));
    info.tag = IO_REPARSE_TAG_SYMLINK;
    info.length = 12 + 2 * n;
    info.flags = 1; // SYMLINK_FLAG_RELATIVE
    info.size = info.printed = info.printSize = n;
    std::memcpy(info.target, name.data(), n);
    std::memcpy(info.target + name.size(), name.data(), n);
    auto file = child(path.parent, path.leaf, GENERIC_WRITE | DELETE, FILE_NON_DIRECTORY_FILE, true);
    if (!file)
        return diagnostic("linkFailed");
    DWORD done{};
    if (DeviceIoControl(file.value, FSCTL_SET_REPARSE_POINT, &info, 8 + info.length, nullptr, 0, &done, nullptr))
        return outcome("linked");
    FILE_DISPOSITION_INFO remove{TRUE};
    if (!SetFileInformationByHandle(file.value, FileDispositionInfo, &remove, sizeof(remove)))
        return diagnostic("cleanupFailed");
    return diagnostic("linkFailed");
}
HAP_STD(input,LinkTarget) {
    Target t(a, b, FILE_READ_ATTRIBUTES);
    alignas(DWORD) std::array<unsigned char, MAXIMUM_REPARSE_DATA_BUFFER_SIZE> data{};
    DWORD n{};
    if (!t.file || !DeviceIoControl(t.file.value, FSCTL_GET_REPARSE_POINT, nullptr, 0,
                                    data.data(), static_cast<DWORD>(data.size()), &n, nullptr) || n < 20)
        return outcome("unavailable");
    struct Link { DWORD tag; WORD length, reserved, start, size, printed, printSize; DWORD flags; } info{};
    std::memcpy(&info, data.data(), sizeof(info));
    if (info.tag != IO_REPARSE_TAG_SYMLINK || (info.start | info.size) % 2 ||
        sizeof(info) + info.start + info.size > n)
        return outcome("unavailable");
    std::wstring name(info.size / 2, L'\0');
    std::memcpy(name.data(), data.data() + sizeof(info) + info.start, info.size);
    return tag("link", record({{"relative", flag((info.flags & 1) != 0)}, {"target", text(narrow(name))}}));
}
namespace {
// NT EA records have a byte-sized name and a 16-bit binary value.
V ea(const V& grant, const V& spec, bool write) {
    Target t(grant, field(spec, "path"), write ? FILE_WRITE_EA : FILE_READ_EA);
    auto name = string(field(spec, "name"));
    if (name.empty() || name.size() > 255 || !(write ? t.writable() : t.regular()))
        return outcome("unavailable");
    IO_STATUS_BLOCK status{};
    if (write) {
        auto value = octets(field(spec, "bytes"));
        if (value.size() > 65535)
            return outcome("range");
        std::vector<unsigned char> entry(9 + name.size() + value.size());
        entry[5] = static_cast<unsigned char>(name.size());
        WORD length = static_cast<WORD>(value.size());
        std::memcpy(entry.data()+6, &length, 2);
        std::memcpy(entry.data()+8, name.c_str(), name.size()+1);
        std::memcpy(entry.data()+9+name.size(), value.data(), value.size());
        return NtSetEaFile(t.file.value, &status, entry.data(), static_cast<ULONG>(entry.size())) >= 0
                   ? outcome("changed") : outcome("unavailable");
    }
    std::vector<unsigned char> key(6 + name.size()), data(65536);
    key[4] = static_cast<unsigned char>(name.size());
    std::memcpy(key.data()+5, name.c_str(), name.size()+1);
    if (NtQueryEaFile(t.file.value, &status, data.data(), static_cast<ULONG>(data.size()), TRUE,
                      key.data(), static_cast<ULONG>(key.size()), nullptr, TRUE) < 0 || status.Information < 9)
        return outcome("unavailable");
    WORD n{};
    std::memcpy(&n, data.data()+6, 2);
    size_t at = 9u + data[5];
    if (at + n > status.Information || at + n > data.size())
        return outcome("unavailable");
    return n ? tag("bytes", bytes({reinterpret_cast<const char*>(data.data()+at), n})) : outcome("missing");
}
} // namespace
HAP_STD(input,Attribute) { return ea(a, b, false); }
HAP_STD(output,SetAttribute) { return ea(a, b, true); }
} // namespace hap::rt::lib

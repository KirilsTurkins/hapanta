#include "standard/data/providers.hpp"
#include "standard/system/root.hpp"
#include "standard/system/view.hpp"
#include <winioctl.h>

namespace hap::rt::lib {
using namespace rooted;
namespace {
bool managed(const Root& root, const Location& path) {
    return root.manage && path.parent && !path.leaf.empty();
}
// In-place changes must never propagate to another hard-linked name.
bool single(HANDLE file) {
    FILE_STANDARD_INFO info{};
    return GetFileInformationByHandleEx(file, FileStandardInfo, &info, sizeof(info)) &&
           info.NumberOfLinks == 1;
}
struct Disk final : Opaque {
    std::shared_ptr<Root> root;
    Location where;
    NativeHandle file, mapping;
    void* view = nullptr;
    size_t length = 0;
    bool writable = false, append = false;
    explicit Disk(std::shared_ptr<Root> owner, const V& path) : root(std::move(owner)), where(*root, path) {}
    bool close() {
        bool ok = !view || UnmapViewOfFile(std::exchange(view, nullptr));
        if (mapping)
            ok &= mapping.close();
        if (file)
            ok &= file.close();
        return ok;
    }
    ~Disk() {
        close();
    }
};
} // namespace

HAP_STD(output,Directory) {
    auto root = handle<Root>(a);
    Location path(*root, b);
    if (!managed(*root, path))
        return diagnostic("createFailed");
    auto created = child(path.parent, path.leaf, FILE_LIST_DIRECTORY, FILE_DIRECTORY_FILE, true);
    if (created)
        return outcome("created");
    auto dir = child(path.parent, path.leaf, FILE_READ_ATTRIBUTES, FILE_DIRECTORY_FILE);
    return dir && ordinary(dir.value) ? outcome("exists") : diagnostic("createFailed");
}
HAP_STD(output,Temporary) {
    auto root = handle<Root>(a);
    if (!root->manage)
        return diagnostic("createFailed");
    auto name = random_leaf(L".hapanta-temp-");
    auto created = child(root->handle.value, name, FILE_READ_ATTRIBUTES,
                         truth(b) ? FILE_DIRECTORY_FILE : FILE_NON_DIRECTORY_FILE, true);
    if (!created)
        return diagnostic("createFailed");
    return tag("opened", text(narrow(name)));
}
HAP_STD(output,Remove) {
    auto root = handle<Root>(a);
    Location path(*root, b);
    if (!managed(*root, path))
        return diagnostic("removeFailed");
    auto file = child(path.parent, path.leaf, DELETE);
    FILE_DISPOSITION_INFO info{TRUE};
    if (!file || !SetFileInformationByHandle(file.value, FileDispositionInfo, &info, sizeof(info)) ||
        !file.close())
        return diagnostic("removeFailed");
    return outcome("removed");
}
HAP_STD(output,Move) {
    auto root = handle<Root>(a);
    Location from(*root, field(b, "from")), to(*root, field(b, "to"));
    if (!managed(*root, from) || !managed(*root, to))
        return diagnostic("moveFailed");
    auto file = child(from.parent, from.leaf, DELETE);
    if (!file || !ordinary(file.value) || !rename_entry(file.value, to.parent, to.leaf, false))
        return diagnostic("moveFailed");
    return outcome("moved");
}
HAP_STD(output,Protect) {
    auto root = handle<Root>(a);
    Location path(*root, field(b, "path"));
    if (!managed(*root, path))
        return diagnostic("permissionsFailed");
    auto h = child(path.parent, path.leaf, FILE_WRITE_ATTRIBUTES, FILE_NON_DIRECTORY_FILE);
    if (!h || !ordinary(h.value) || !single(h.value))
        return diagnostic("permissionsFailed");
    FILE_BASIC_INFO info{};
    auto attr = attributes(h.value) & ~(FILE_ATTRIBUTE_NORMAL | FILE_ATTRIBUTE_READONLY);
    if (truth(field(b, "readOnly")))
        attr |= FILE_ATTRIBUTE_READONLY;
    info.FileAttributes = attr ? attr : FILE_ATTRIBUTE_NORMAL;
    if (!SetFileInformationByHandle(h.value, FileBasicInfo, &info, sizeof(info)))
        return diagnostic("permissionsFailed");
    return outcome("changed");
}

HAP_STD(disk,Open) {
    auto root = handle<Root>(a);
    auto disk = std::make_shared<Disk>(root, field(b, "path"));
    auto& path = disk->where;
    bool write = truth(field(b, "write"));
    auto mode = string(field(b, "mode"));
    bool append = mode == "append";
    if (!root->read || !path.parent || path.leaf.empty() || (write && !root->manage))
        return diagnostic("openFailed");
    auto access = FILE_READ_DATA | (write ? (append ? FILE_APPEND_DATA : FILE_WRITE_DATA) : 0);
    disk->file = child(path.parent, path.leaf, access, FILE_NON_DIRECTORY_FILE, mode == "create");
    if (!disk->file && append && write)
        disk->file = child(path.parent, path.leaf, access, FILE_NON_DIRECTORY_FILE, true);
    HANDLE file = disk->file.value;
    if (!disk->file || !ordinary(file) || (write && !single(file)))
        return diagnostic("openFailed");
    disk->writable = write;
    disk->append = append;
    if (mode == "map") {
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0 ||
            static_cast<size_t>(size.QuadPart) > root->max_bytes)
            return outcome("range");
        disk->length = static_cast<size_t>(size.QuadPart);
        disk->mapping = NativeHandle(
            CreateFileMappingW(file, nullptr, write ? PAGE_READWRITE : PAGE_READONLY, 0, 0, nullptr));
        if (!disk->mapping)
            return diagnostic("openFailed");
        disk->view = MapViewOfFile(disk->mapping.value, write ? FILE_MAP_WRITE : FILE_MAP_READ, 0, 0, 0);
        if (!disk->view)
            return diagnostic("openFailed");
    }
    if (mode == "lock") {
        auto offset = count(field(b, "offset")), length = count(field(b, "length"));
        OVERLAPPED range{};
        range.Offset = static_cast<DWORD>(offset);
        range.OffsetHigh = static_cast<DWORD>(offset >> 32);
        auto flags = LOCKFILE_FAIL_IMMEDIATELY | (write ? LOCKFILE_EXCLUSIVE_LOCK : 0);
        if (!LockFileEx(file, flags, 0, static_cast<DWORD>(length), static_cast<DWORD>(length >> 32), &range))
            return GetLastError() == ERROR_LOCK_VIOLATION ? outcome("busy") : diagnostic("lockFailed");
    }
    return tag("opened", resource(disk));
}
HAP_STD(disk,Access) {
    auto d = handle<Disk>(a);
    const auto file = d->file.value;
    if (!d->file)
        return outcome("closed");
    const auto op = string(field(b, "op"));
    if (op == "size") {
        LARGE_INTEGER n{};
        if (!GetFileSizeEx(file, &n))
            return diagnostic("readFailed");
        return tag("size", integer(n.QuadPart));
    }
    if (op == "flush") {
        if (!d->writable || (d->view && !FlushViewOfFile(d->view, 0)) || !FlushFileBuffers(file))
            return diagnostic("flushFailed");
        return outcome("flushed");
    }
    if (op == "sparse" || op == "zero") {
        if (!d->writable)
            return outcome("readOnly");
        DWORD done{};
        if (op == "sparse")
            return DeviceIoControl(file, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &done, nullptr)
                       ? outcome("sparse") : diagnostic("sparseFailed");
        auto offset = count(field(b, "offset")), length = count(field(b, "length"));
        if (offset > d->root->max_bytes || length > d->root->max_bytes - offset)
            return outcome("range");
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(file, &size))
            return diagnostic("zeroFailed");
        if (offset + length > static_cast<uint64_t>(size.QuadPart))
            return outcome("range");
        FILE_ZERO_DATA_INFORMATION region{};
        region.FileOffset.QuadPart = static_cast<LONGLONG>(offset);
        region.BeyondFinalZero.QuadPart = static_cast<LONGLONG>(offset + length);
        return DeviceIoControl(file, FSCTL_SET_ZERO_DATA, &region, sizeof(region), nullptr, 0, &done, nullptr)
                   ? outcome("zeroed") : diagnostic("zeroFailed");
    }
    if (op == "position") {
        LARGE_INTEGER result{};
        if (!SetFilePointerEx(file, {}, &result, FILE_CURRENT))
            return diagnostic("seekFailed");
        return tag("position", integer(result.QuadPart));
    }
    auto cap = d->root->max_bytes;
    size_t offset = 0;
    if (has(b, "offset")) {
        offset = count(field(b, "offset"));
        if (offset > cap)
            return outcome("range");
        LARGE_INTEGER distance{};
        distance.QuadPart = static_cast<LONGLONG>(offset);
        if (!d->view && !SetFilePointerEx(file, distance, nullptr, FILE_BEGIN))
            return diagnostic("seekFailed");
    } else {
        LARGE_INTEGER current{};
        if (!SetFilePointerEx(file, {}, &current, d->append ? FILE_END : FILE_CURRENT))
            return diagnostic("seekFailed");
        offset = static_cast<size_t>(current.QuadPart);
        if (offset > cap)
            return outcome("range");
    }
    if (op == "seek")
        return tag("position", natural(offset));
    if (op == "truncate")
        return d->writable && SetEndOfFile(file) ? outcome("truncated") : diagnostic("truncateFailed");
    if (op == "read") {
        size_t n = count(field(b, "count"));
        if (n > cap - offset)
            return outcome("range");
        if (d->view && (offset > d->length || n > d->length - offset))
            return outcome("range");
        Bytes data(n);
        if (n && d->view) {
            if (!copy_view(data.data(), static_cast<char*>(d->view) + offset, n))
                return diagnostic("readFailed");
        } else if (n) {
            DWORD done{};
            if (!ReadFile(file, data.data(), static_cast<DWORD>(n), &done, nullptr))
                return diagnostic("readFailed");
            data.resize(done);
        }
        auto shape = vector_shape(data.size());
        return tag("bytes", stored(Kind::u8, std::move(data), std::move(shape)));
    }
    if (op != "write" || !d->writable)
        return diagnostic("writeFailed");
    const auto data = field(b, "bytes");
    auto span = octet_view(data);
    if (span.size() > cap - offset)
        return outcome("range");
    if (d->view) {
        if (offset > d->length || span.size() > d->length - offset)
            return outcome("range");
        if (!span.empty() && !copy_view(static_cast<char*>(d->view) + offset, span.data(), span.size()))
            return diagnostic("writeFailed");
    } else if (!span.empty()) {
        DWORD done{};
        if (!WriteFile(file, span.data(), static_cast<DWORD>(span.size()), &done, nullptr) ||
            done != span.size())
            return tag("writeFailed", natural(done));
    }
    return tag("written", natural(span.size()));
}
HAP_STD(disk,Close) {
    auto d = handle<Disk>(b);
    return d->close() ? outcome("closed") : diagnostic("closeFailed");
}

// A separate overlapped handle leaves the root enumeration cursor untouched.
// Drain cancellation before allowing the kernel's output buffer to leave scope.
HAP_STD(input,Watch) {
    auto root = handle<Root>(a);
    Location path(*root, field(b, "path"));
    if (!root->read || !root->selected.empty() || !path.parent)
        return diagnostic("watchFailed");
    NativeHandle dir;
    if (!path.leaf.empty()) {
        dir = child(path.parent, path.leaf, directory, FILE_DIRECTORY_FILE);
        if (!dir || !ordinary(dir.value))
            return diagnostic("watchFailed");
    }
    // ReOpenFile denies directory handles on this host. An empty NT name
    // reopens the retained directory itself without a DOS path lookup.
    UNICODE_STRING self{};
    OBJECT_ATTRIBUTES attributes{};
    InitializeObjectAttributes(&attributes, &self, OBJ_CASE_INSENSITIVE, dir ? dir.value : path.parent,
                               nullptr);
    IO_STATUS_BLOCK status{};
    NativeHandle watcher;
    if (NtCreateFile(&watcher.value, directory, &attributes, &status, nullptr, FILE_ATTRIBUTE_NORMAL, share,
                     FILE_OPEN, FILE_DIRECTORY_FILE | FILE_OPEN_REPARSE_POINT, nullptr, 0) < 0)
        return diagnostic("watchFailed");
    NativeHandle event(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    if (!watcher || !event)
        return diagnostic("watchFailed");
    std::array<DWORD, 8192> buffer{};
    OVERLAPPED operation{};
    operation.hEvent = event.value;
    constexpr DWORD actions = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME |
                              FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE |
                              FILE_NOTIFY_CHANGE_ATTRIBUTES;
    const auto end = Monotonic::now() + std::chrono::milliseconds(count(field(b, "timeoutMs")));
    if (!ReadDirectoryChangesW(watcher.value, buffer.data(), sizeof(buffer), FALSE, actions, nullptr,
                               &operation, nullptr))
        return diagnostic("watchFailed");
    DWORD used{};
    auto cancel = [&] {
        CancelIoEx(watcher.value, &operation);
        GetOverlappedResult(watcher.value, &operation, &used, TRUE);
    };
    try {
        for (;;) {
            context.poll();
            auto left = std::chrono::ceil<std::chrono::milliseconds>(end - Monotonic::now()).count();
            auto state =
                WaitForSingleObject(event.value, static_cast<DWORD>(std::clamp<long long>(left, 0, 20)));
            if (state == WAIT_OBJECT_0)
                break;
            if (left <= 0 || state != WAIT_TIMEOUT) {
                cancel();
                return state == WAIT_TIMEOUT ? outcome("timeout") : diagnostic("watchFailed");
            }
        }
    } catch (...) {
        cancel();
        throw;
    }
    if (!GetOverlappedResult(watcher.value, &operation, &used, FALSE))
        return diagnostic("watchFailed");
    if (!used)
        return outcome("overflow");
    Cells changes;
    auto* entry = reinterpret_cast<FILE_NOTIFY_INFORMATION*>(buffer.data());
    for (;;) {
        std::wstring name(entry->FileName, entry->FileNameLength / sizeof(wchar_t));
        if (!safe_name(name))
            return outcome("overflow");
        changes.push_back(record({{"name", text(narrow(name))}, {"action", natural(entry->Action)}}));
        if (!entry->NextEntryOffset)
            break;
        entry = reinterpret_cast<FILE_NOTIFY_INFORMATION*>(reinterpret_cast<char*>(entry) +
                                                           entry->NextEntryOffset);
    }
    return tag("events", boxed(changes));
}
} // namespace hap::rt::lib

#include "standard/security/grant.hpp"
#include "standard/system/path.hpp"
#include "standard/system/streams.hpp"
#include "standard/data/providers.hpp"
#include "standard/system/system.hpp"
#include "standard/desktop/windows.hpp"
#include "standard/system/root.hpp"

namespace hap::rt::lib {
using namespace rooted;
namespace {
struct Reader final : SystemPort {
    // Retain every parent without delete sharing for the full read scope.
    std::vector<NativeHandle> parents;
    NativeHandle file;
    ReadBlocks blocks;

    Reader(Location&& where, NativeHandle h, size_t limit, size_t chunk)
        : parents(std::move(where.parents)), file(std::move(h)), blocks(limit, chunk) {}

    V dispatch(const host::Import& api, SystemCall call, const V& data_or_unit) override {
        require(api.access == host::Access::file, "expected a file operation");
        require(bool(file), "read after close");
        if (api.abi == host::Abi::close_handle) {
            auto raw = std::exchange(file.value, INVALID_HANDLE_VALUE);
            auto closed = call(raw, nullptr, 0, nullptr);
            parents.clear();
            if (!closed)
                return tag("closeFailed", text("close"));
            return outcome("closed");
        }
        return blocks.next(api, call, file.value, data_or_unit);
    }
};

struct Staged {
    NativeHandle file;
    bool published = false;
    explicit Staged(HANDLE parent) {
        file = child(parent, random_leaf(L".hapanta-stage-"), FILE_WRITE_DATA | DELETE,
                     FILE_NON_DIRECTORY_FILE, true);
    }
    bool discard() {
        FILE_DISPOSITION_INFO info{TRUE};
        if (!SetFileInformationByHandle(file.value, FileDispositionInfo, &info, sizeof(info)))
            return false;
        return file.close();
    }
    bool publish(HANDLE parent, const std::wstring& name) {
        published = rename_entry(file.value, parent, name, true);
        return published;
    }
    ~Staged() {
        if (file && !published)
            discard();
    }
};
// The root and each non-replaceable parent must survive the entire
// transaction. The duplicated data handle can be flushed and closed
// before publishing through the independent rename handle.
struct Replacement final : SystemPort {
    std::shared_ptr<Root> root;
    Location where;
    Staged stage;
    NativeHandle writer;
    WriteBlocks blocks;

    Replacement(std::shared_ptr<Root> grant, Location&& destination)
        : root(std::move(grant)), where(std::move(destination)), stage(where.parent),
          blocks(root->max_bytes) {
        HANDLE dup{};
        if (stage.file && DuplicateHandle(GetCurrentProcess(), stage.file.value, GetCurrentProcess(), &dup, 0,
                                          FALSE, DUPLICATE_SAME_ACCESS))
            writer = NativeHandle(dup);
    }
    V dispatch(const host::Import& api, SystemCall call, const V& part) override {
        require(api.access == host::Access::file && writer, "expected an open staged file");
        if (api.abi == host::Abi::close_handle) {
            auto raw = std::exchange(writer.value, INVALID_HANDLE_VALUE);
            return blocks.closed(call(raw, nullptr, 0, nullptr) != 0);
        }
        return blocks.write(api, call, writer.value, part);
    }
};
} // namespace
V selected_file(const std::wstring& absolute, bool save) {
    auto slash = absolute.find_last_of(L"\\/");
    require(slash != absolute.npos, "expected an absolute file");
    auto parent = absolute.substr(0, slash + 1);
    auto name = absolute.substr(slash + 1);
    require(safe_name(name), "unavailable file");
    auto root = std::make_shared<Root>();
    root->read = !save;
    root->replace = save;
    root->selected = name;
    root->handle =
        NativeHandle(CreateFileW(parent.c_str(), directory, share, nullptr, OPEN_EXISTING,
                                 FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    require(root->handle && ordinary(root->handle.value) &&
                (attributes(root->handle.value) & FILE_ATTRIBUTE_DIRECTORY),
            "unavailable file");
    return record({{"file", resource(root)}, {"path", unit()}, {"name", text(narrow(name))}});
}
HAP_GRANT(files) {
    auto root = std::make_shared<Root>();
    const auto path = root->select(value);
    root->handle =
        NativeHandle(CreateFileW(wide(path).c_str(), directory, share, nullptr, OPEN_EXISTING,
                                 FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    require(root->handle && ordinary(root->handle.value) &&
                (attributes(root->handle.value) & FILE_ATTRIBUTE_DIRECTORY),
            "cannot acquire file root");
    return resource(root);
}
HAP_STD(input,Open) {
    auto root = handle<Root>(a);
    Location where(*root, field(b, "path"));
    if (!root->read || !where.parent || where.leaf.empty())
        return diagnostic("openFailed");
    auto h = child(where.parent, where.leaf, FILE_READ_DATA, FILE_NON_DIRECTORY_FILE);
    if (!h || !ordinary(h.value))
        return diagnostic("openFailed");
    auto block = has(b, "chunk") ? count(field(b, "chunk")) : 16384;
    require(block && block <= 16384, "invalid read chunk size");
    return tag("opened",
               resource(std::make_shared<Reader>(std::move(where), std::move(h), root->max_bytes, block)));
}
HAP_STD(input,Metadata) {
    auto root = handle<Root>(a);
    Location where(*root, b);
    if (!root->read || !where.parent)
        return diagnostic("inspectFailed");
    NativeHandle h;
    if (!where.leaf.empty()) {
        h = child(where.parent, where.leaf, FILE_READ_ATTRIBUTES);
        if (!h)
            return diagnostic("inspectFailed");
    }
    auto file = h ? h.value : where.parent;
    FILE_BASIC_INFO info{};
    if (!GetFileInformationByHandleEx(file, FileBasicInfo, &info, sizeof(info)))
        return diagnostic("inspectFailed");
    auto attr = info.FileAttributes;
    const bool link = attr & FILE_ATTRIBUTE_REPARSE_POINT;
    const bool folder = attr & FILE_ATTRIBUTE_DIRECTORY;
    const bool disk = !link && !folder && GetFileType(file) == FILE_TYPE_DISK;
    V size = outcome("unknown");
    LARGE_INTEGER n{};
    if (disk && GetFileSizeEx(file, &n))
        size = tag("known", integer(n.QuadPart));
    return tag("metadata", record({{"link", flag(link)},
                                   {"readOnly", flag(attr & FILE_ATTRIBUTE_READONLY)},
                                   {"hidden", flag(attr & FILE_ATTRIBUTE_HIDDEN)},
                                   {"created", integer(info.CreationTime.QuadPart)},
                                   {"modified", integer(info.LastWriteTime.QuadPart)},
                                   {"accessed", integer(info.LastAccessTime.QuadPart)},
                                   {"directory", flag(folder)},
                                   {"disk", flag(disk)},
                                   {"size", std::move(size)}}));
}
HAP_STD(input,Entries) {
    auto root = handle<Root>(a);
    Location where(*root, b);
    if (!root->read || !root->selected.empty() || !where.parent)
        return diagnostic("listFailed");
    NativeHandle h;
    if (!where.leaf.empty()) {
        h = child(where.parent, where.leaf, directory, FILE_DIRECTORY_FILE);
        if (!h || !ordinary(h.value))
            return diagnostic("listFailed");
    }
    auto file = h ? h.value : where.parent;
    std::lock_guard lock(root->listing);
    std::vector<unsigned char> data(65536);
    Strings names;
    Bytes types;
    auto type = FileIdBothDirectoryRestartInfo;
    while (GetFileInformationByHandleEx(file, type, data.data(), static_cast<DWORD>(data.size()))) {
        auto entry = reinterpret_cast<FILE_ID_BOTH_DIR_INFO*>(data.data());
        for (;;) {
            std::wstring_view part(entry->FileName, entry->FileNameLength / sizeof(wchar_t));
            if (part != L"." && part != L"..") {
                if (!safe_name(part))
                    return diagnostic("listFailed");
                try {
                    names.push_back(narrow(part));
                    const auto flags = entry->FileAttributes;
                    const auto kind = flags & FILE_ATTRIBUTE_REPARSE_POINT ? EntryType::link
                                    : flags & FILE_ATTRIBUTE_DIRECTORY ? EntryType::directory : EntryType::other;
                    types.push_back(static_cast<uint8_t>(kind));
                } catch (const std::invalid_argument&) {
                    return diagnostic("listFailed");
                }
            }
            if (!entry->NextEntryOffset)
                break;
            entry = reinterpret_cast<FILE_ID_BOTH_DIR_INFO*>(reinterpret_cast<unsigned char*>(entry) +
                                                             entry->NextEntryOffset);
        }
        type = FileIdBothDirectoryInfo;
        context.poll();
    }
    if (GetLastError() != ERROR_NO_MORE_FILES)
        return diagnostic("listFailed");
    return directory_entries(std::move(names), std::move(types));
}
HAP_STD(output,Stage) {
    auto root = handle<Root>(a);
    Location where(*root, field(b, "path"));
    if (!root->replace || !where.parent || where.leaf.empty())
        return diagnostic("openFailed");
    auto existing = child(where.parent, where.leaf, FILE_READ_ATTRIBUTES);
    if (existing && !ordinary(existing.value))
        return diagnostic("openFailed");
    auto transaction = std::make_shared<Replacement>(std::move(root), std::move(where));
    if (!transaction->writer)
        return diagnostic("openFailed");
    return tag("opened", resource(std::move(transaction)));
}
HAP_STD(output,Publish) {
    auto txn = handle<Replacement>(b);
    require(txn->blocks.sealed && !txn->stage.published, "expected a sealed replacement");
    context.poll();
    if (!txn->stage.publish(txn->where.parent, txn->where.leaf))
        return diagnostic("replaceFailed");
    return outcome("published");
}
HAP_STD(output,Dispose) {
    auto txn = handle<Replacement>(b);
    bool writer_closed = txn->writer.close();
    bool disposed = txn->stage.published ? txn->stage.file.close() : txn->stage.discard();
    if (!writer_closed || !disposed)
        return diagnostic("closeFailed");
    return outcome("closed");
}
} // namespace hap::rt::lib

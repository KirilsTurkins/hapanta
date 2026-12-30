#include "platform/posix/root.hpp"
#include "platform/posix/time.hpp"
#include "standard/data/unicode.hpp"
#include <dirent.h>
#include <stdio.h>
#include "standard/security/grant.hpp"
#include "standard/data/providers.hpp"

namespace hap::rt::lib {
using namespace rooted;
namespace {
struct Reader final : SystemPort {
    Descriptor file;
    ReadBlocks blocks;
    Reader(Descriptor h, size_t limit, size_t chunk) : file(std::move(h)), blocks(limit, chunk) {}

    V dispatch(const host::Import& api, SystemCall call, const V& data_or_unit) override {
        require(api.access == host::Access::file && file, "expected an open file");
        if (api.abi == host::Abi::close_handle) {
            if (!call(&file.fd, nullptr, 0, nullptr))
                return tag("closeFailed", text("close"));
            return outcome("closed");
        }
        return blocks.next(api, call, &file.fd, data_or_unit);
    }
};

// A staged write has two descriptors. The writer must successfully
// flush and close, while the other pins the original inode until the
// publication or disposal step, even when a user callback faults.
struct Replacement final : SystemPort {
    Location where;
    WriteBlocks blocks;
    std::string stage;
    Descriptor pin, writer;
    bool published = false;
    Replacement(Location&& target, size_t limit)
        : where(std::move(target)), blocks(limit), stage(random_leaf(".hapanta-stage-")) {
        if (stage.empty())
            return;
        pin = beneath(where.parent.fd, stage.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (pin)
            writer = Descriptor(fcntl(pin.fd, F_DUPFD_CLOEXEC, 3));
    }
    V dispatch(const host::Import& api, SystemCall call, const V& part) override {
        require(api.access == host::Access::file && writer, "expected an open staged file");
        if (api.abi == host::Abi::close_handle)
            return blocks.closed(call(&writer.fd, nullptr, 0, nullptr) != 0);
        return blocks.write(api, call, &writer.fd, part);
    }
    bool owns_stage() const {
        struct stat expected{}, current{};
        return pin && !fstat(pin.fd, &expected) &&
               !fstatat(where.parent.fd, stage.c_str(), &current, AT_SYMLINK_NOFOLLOW) &&
               current.st_ino == expected.st_ino && current.st_dev == expected.st_dev;
    }
    bool publish() {
        const auto dir = where.parent.fd;
        if (!owns_stage() || !where.replaceable() || renameat(dir, stage.c_str(), dir, where.name()))
            return false;
        published = true;
        return true;
    }
    bool dispose() {
        const bool closed = writer.close();
        const bool discarded =
            published || !pin || (owns_stage() && !unlinkat(where.parent.fd, stage.c_str(), 0));
        return pin.close() && closed && discarded;
    }
    ~Replacement() {
        dispose();
    }
};
} // namespace

HAP_GRANT(files) {
    auto root = std::make_shared<Root>();
    const auto path = root->select(value);
    require(path.find('\0') == path.npos, "invalid file root");
    root->directory = Descriptor(::open(path.c_str(), directory_flags | O_NOFOLLOW | O_CLOEXEC));
    require(bool(root->directory), "cannot acquire file root");
    return resource(root);
}
HAP_STD(input,Open) {
    auto root = handle<Root>(a);
    Location where(*root, field(b, "path"));
    if (!root->read || !where)
        return diagnostic("openFailed");
    auto file = where.regular(O_RDONLY);
    if (!file)
        return diagnostic("openFailed");
    auto block = has(b, "chunk") ? count(field(b, "chunk")) : 16384;
    require(block && block <= 16384, "invalid read chunk size");
    return tag("opened", resource(std::make_shared<Reader>(std::move(file), root->max_bytes, block)));
}
HAP_STD(input,Metadata) {
    auto root = handle<Root>(a);
    Location where(*root, b);
    if (!root->read || !where.parent)
        return diagnostic("inspectFailed");

    // A symlink has metadata of its own. Never inspect its target. Reading
    // this record must also work for FIFOs and devices without opening them
    // for I/O.
    struct stat attr{};
    uint64_t created = 0, modified{}, accessed{};
    bool hidden = !where.leaf.empty() && where.leaf.front() == '.';
#ifdef __APPLE__
    struct stat parent{};
    if (!where.attributes(attr) || fstat(where.parent.fd, &parent) || attr.st_dev != parent.st_dev ||
        !host_ticks(attr.st_mtimespec.tv_sec, attr.st_mtimespec.tv_nsec, modified) ||
        !host_ticks(attr.st_atimespec.tv_sec, attr.st_atimespec.tv_nsec, accessed))
        return diagnostic("inspectFailed");
    host_ticks(attr.st_birthtimespec.tv_sec, attr.st_birthtimespec.tv_nsec, created);
    hidden = hidden || (attr.st_flags & UF_HIDDEN);
#else
    auto pin = where.open(O_PATH);
    if (!pin || fstat(pin.fd, &attr) || !host_ticks(attr.st_mtim.tv_sec, attr.st_mtim.tv_nsec, modified) ||
        !host_ticks(attr.st_atim.tv_sec, attr.st_atim.tv_nsec, accessed))
        return diagnostic("inspectFailed");
    // Linux filesystems can omit birth time. Never use the inode-change
    // timestamp in its place. Query the pinned node to avoid a second lookup.
    struct statx extra{};
    if (!statx(pin.fd, "", AT_EMPTY_PATH | AT_SYMLINK_NOFOLLOW, STATX_BTIME, &extra) &&
        (extra.stx_mask & STATX_BTIME))
        host_ticks(extra.stx_btime.tv_sec, extra.stx_btime.tv_nsec, created);
#endif
    const bool disk = S_ISREG(attr.st_mode);
    auto size = disk && attr.st_size >= 0 ? tag("known", integer(attr.st_size)) : outcome("unknown");
    return tag("metadata", record({{"link", flag(S_ISLNK(attr.st_mode))},
                                   {"readOnly", flag(!(attr.st_mode & (S_IWUSR | S_IWGRP | S_IWOTH)))},
                                   {"hidden", flag(hidden)},
                                   {"created", natural(created)},
                                   {"modified", natural(modified)},
                                   {"accessed", natural(accessed)},
                                   {"directory", flag(S_ISDIR(attr.st_mode))},
                                   {"disk", flag(disk)},
                                   {"size", std::move(size)}}));
}

HAP_STD(input,Entries) {
    auto root = handle<Root>(a);
    Location where(*root, b);
    // A unit path on a single-file grant denotes one leaf, never its parent.
    if (!root->read || (b.kind == Kind::unit && !where.leaf.empty()))
        return diagnostic("listFailed");
    // A new open description per listing gives each reader its own cursor.
    auto dir = where.open(O_RDONLY | O_DIRECTORY);
    if (!dir)
        return diagnostic("listFailed");
    const auto close_dir = [](DIR* stream) { closedir(stream); };
    std::unique_ptr<DIR, decltype(close_dir)> entries(fdopendir(dir.fd), close_dir);
    if (!entries)
        return diagnostic("listFailed");
    dir.fd = -1; // fdopendir took ownership
    Strings names;
    Bytes types;
    for (;;) {
        errno = 0;
        const auto* entry = readdir(entries.get());
        if (!entry) {
            if (errno)
                return diagnostic("listFailed");
            break;
        }
        const std::string_view name(entry->d_name);
        if (name == "." || name == "..")
            continue;
        if (invalid_utf8(name) != name.npos || !valid_segment(name))
            return diagnostic("listFailed");
        names.emplace_back(name);
        const auto kind = entry->d_type == DT_UNKNOWN ? EntryType::unknown
                        : entry->d_type == DT_DIR ? EntryType::directory
                        : entry->d_type == DT_LNK ? EntryType::link : EntryType::other;
        types.push_back(static_cast<uint8_t>(kind));
        if (names.size() % 256 == 0)
            context.poll();
    }
    return directory_entries(std::move(names), std::move(types));
}
HAP_STD(output,Stage) {
    auto root = handle<Root>(a);
    Location where(*root, field(b, "path"));
    if (!root->replace || !where.replaceable())
        return diagnostic("openFailed");
    auto transaction = std::make_shared<Replacement>(std::move(where), root->max_bytes);
    if (!transaction->writer)
        return diagnostic("openFailed");
    return tag("opened", resource(std::move(transaction)));
}
HAP_STD(output,Publish) {
    auto txn = handle<Replacement>(b);
    require(txn->blocks.sealed && !txn->published, "expected a sealed replacement");
    context.poll();
    return txn->publish() ? outcome("published") : diagnostic("replaceFailed");
}
HAP_STD(output,Dispose) {
    return handle<Replacement>(b)->dispose() ? outcome("closed") : diagnostic("closeFailed");
}

// The project starter stages a complete tree inside its managed root.
// The Hapanta file operations walk and clean that tree. Each provider
// acts on just one child of a pinned parent, never a path from the CWD.
HAP_STD(output,Directory) {
    auto root = handle<Root>(a);
    Location path(*root, b);
    if (!root->manage || !path)
        return diagnostic("createFailed");
    if (!mkdirat(path.parent.fd, path.name(), 0700))
        return outcome("created");
    return errno == EEXIST && path.open(directory_flags) ? outcome("exists") : diagnostic("createFailed");
}
HAP_STD(output,Temporary) {
    auto root = handle<Root>(a);
    if (!root->manage)
        return diagnostic("createFailed");
    auto name = random_leaf(".hapanta-temp-");
    if (name.empty())
        return diagnostic("createFailed");
    auto parent = root->directory.fd;
    if (truth(b)) {
        if (mkdirat(parent, name.c_str(), 0700))
            return diagnostic("createFailed");
    } else if (!beneath(parent, name.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600))
        return diagnostic("createFailed");
    return tag("opened", text(name));
}
HAP_STD(output,Remove) {
    auto root = handle<Root>(a);
    Location path(*root, b);
    struct stat attr{};
    if (!root->manage || !path || !path.attributes(attr) ||
        unlinkat(path.parent.fd, path.name(), S_ISDIR(attr.st_mode) ? AT_REMOVEDIR : 0))
        return diagnostic("removeFailed");
    return outcome("removed");
}
HAP_STD(output,Move) {
    auto root = handle<Root>(a);
    Location from(*root, field(b, "from")), to(*root, field(b, "to"));
    struct stat attr{};
    if (!root->manage || !from || !to || !from.attributes(attr) ||
        !(S_ISREG(attr.st_mode) || S_ISDIR(attr.st_mode)))
        return diagnostic("moveFailed");
    // Make the destination check atomic with the move, including when
    // both source and destination are directories.
#ifdef __APPLE__
    int result = renameatx_np(from.parent.fd, from.name(), to.parent.fd, to.name(), RENAME_EXCL);
#else
    int result = renameat2(from.parent.fd, from.name(), to.parent.fd, to.name(), RENAME_NOREPLACE);
#endif
    return result ? diagnostic("moveFailed") : outcome("moved");
}
} // namespace hap::rt::lib

#pragma once
#include "platform/posix/descriptor.hpp"
#include "standard/security/security.hpp"
#include <cerrno>
#include <fcntl.h>
#include <filesystem>
#include <sys/file.h>
#include <sys/stat.h>

namespace hap::rt::lib::db::local::io {
using Handle = int;
inline std::filesystem::path path(const std::string& value) {
    check(value.find('\0') == value.npos, "denied");
    return value;
}
inline uint64_t length(Handle fd) {
    struct stat status{};
    check(!fstat(fd, &status) && status.st_size >= 0, "unavailable");
    return static_cast<uint64_t>(status.st_size);
}
inline std::string block(Handle fd, uint64_t offset, size_t count) {
    check(count <= max_frame && offset < limit && count <= limit - offset, "limit");
    std::string bytes(count, 0);
    for (size_t done = 0; done < count;) {
        auto n = pread(fd, bytes.data() + done, count - done, static_cast<off_t>(offset + done));
        if (n < 0 && errno == EINTR)
            continue;
        check(n > 0, "readFailed");
        done += static_cast<size_t>(n);
    }
    return bytes;
}
inline void write(Handle fd, uint64_t offset, std::string_view bytes) {
    check(offset < limit && bytes.size() <= limit - offset, "limit");
    while (!bytes.empty()) {
        auto n = pwrite(fd, bytes.data(), bytes.size(), static_cast<off_t>(offset));
        if (n < 0 && errno == EINTR)
            continue;
        check(n > 0, "writeFailed");
        offset += static_cast<size_t>(n);
        bytes.remove_prefix(static_cast<size_t>(n));
    }
}
inline void flush(Handle fd) {
#ifdef __APPLE__
    if (!fcntl(fd, F_FULLFSYNC))
        return;
#endif
    int r;
    do {
        r = fsync(fd);
    } while (r && errno == EINTR);
    check(!r, "writeFailed");
}

// Open in the destination directory. Publish with one no-replace link
// only after writing and syncing the complete image. Keep cleanup tied to
// this descriptor so an unrelated file at the temporary name is safe.
class Snapshot {
    posix::Descriptor directory, file;
    std::string name, draft;
    bool same() const noexcept {
        struct stat saved{}, now{};
        return file && !draft.empty() && !fstat(value, &saved) &&
               !fstatat(directory.fd, draft.c_str(), &now, AT_SYMLINK_NOFOLLOW) &&
               saved.st_ino == now.st_ino && saved.st_dev == now.st_dev;
    }

  public:
    int value = -1;
    explicit Snapshot(const std::string& address) {
        auto destination = path(address);
        name = destination.filename().native();
        check(!name.empty() && name != "." && name != "..", "denied");
        auto parent = destination.parent_path();
        directory = posix::Descriptor(
            ::open(parent.empty() ? "." : parent.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
        check(bool(directory), "backupFailed");
        draft = ".hapanta-data-" + random_hex(16);
        file = posix::Descriptor(
            openat(directory.fd, draft.c_str(), O_CREAT | O_EXCL | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600));
        check(bool(file), "backupFailed");
        value = file.fd;
    }
    ~Snapshot() {
        if (same())
            unlinkat(directory.fd, draft.c_str(), 0);
    }
    void publish() {
        flush(value);
        check(same(), "backupFailed");
        if (linkat(directory.fd, draft.c_str(), directory.fd, name.c_str(), 0))
            throw Error(errno == EEXIST ? "destinationNotEmpty" : "backupFailed");
        if (!unlinkat(directory.fd, draft.c_str(), 0))
            draft.clear();
        // After publication, a failed directory sync leaves the outcome
        // uncertain. Never imply that it is safe to replace the target.
        int r;
        do {
            r = fsync(directory.fd);
        } while (r && errno == EINTR);
        check(!r, "indeterminate");
    }
    posix::Descriptor take() {
        return std::move(file);
    }
};
struct Database {
    posix::Descriptor file;
    std::unique_ptr<Snapshot> pending;
    int value = -1;
    bool fresh = false;
    explicit Database(const std::string& address, bool create) {
        auto destination = path(address);
        file = posix::Descriptor(::open(destination.c_str(), O_RDWR | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
        if (!file && create && errno == ENOENT) {
            pending = std::make_unique<Snapshot>(address);
            value = pending->value;
            fresh = true;
            return;
        }
        check(bool(file), "unavailable");
        struct stat info{};
        check(!fstat(file.fd, &info) && S_ISREG(info.st_mode), "denied");
        value = file.fd;
    }
    explicit operator bool() const {
        return value >= 0;
    }
    void initialize() {
        try {
            pending->publish();
        } catch (const Error& e) {
            if (e.kind == "destinationNotEmpty")
                throw Error("busy");
            throw;
        }
        file = pending->take();
        pending.reset();
    }
    bool acquire(bool exclusive) {
        if (!flock(value, (exclusive ? LOCK_EX : LOCK_SH) | LOCK_NB))
            return true;
        check(errno == EWOULDBLOCK || errno == EINTR, "unavailable");
        return false;
    }
    void release() noexcept {
        int r;
        do {
            r = flock(value, LOCK_UN);
        } while (r && errno == EINTR);
        if (r) {
            file.close();
            pending.reset();
            value = -1;
        }
    }
};
} // namespace hap::rt::lib::db::local::io

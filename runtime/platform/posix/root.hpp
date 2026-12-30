#pragma once

#include "platform/posix/descriptor.hpp"
#include "standard/system/file_transfer.hpp"
#include "standard/system/path.hpp"
#include <cerrno>
#include <fcntl.h>
#ifdef __APPLE__
#include <stdlib.h>
#else
#include <linux/openat2.h>
#include <sys/random.h>
#include <sys/syscall.h>
#endif
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace hap::rt::lib::rooted {
using posix::Descriptor;

struct Root final : Opaque, FileAccess {
    Descriptor directory;
    std::string selected;
};

inline V diagnostic(std::string op) {
    return tag(std::move(op), text("unavailable"));
}

// path_parts has already rejected absolute paths and dot components.
// Resolve the entire parent without following links. All leaf operations
// retain this descriptor even when the name is replaced concurrently.
#ifdef __APPLE__
inline constexpr int directory_flags = O_DIRECTORY | O_RDONLY;
#else
inline constexpr int directory_flags = O_DIRECTORY | O_PATH;
#endif
inline Descriptor beneath(int parent, const char* path, int flags, unsigned mode = 0) {
#ifdef __APPLE__
    Descriptor child(openat(parent, path, flags | O_CLOEXEC | O_NOFOLLOW_ANY, mode));
    struct stat root{}, actual{};
    if (!child || fstat(parent, &root) || fstat(child.fd, &actual) || root.st_dev != actual.st_dev)
        return {};
    return child;
#else
    open_how how{};
    how.flags = static_cast<unsigned>(flags | O_CLOEXEC | O_NOFOLLOW);
    how.mode = mode;
    how.resolve = RESOLVE_BENEATH | RESOLVE_NO_SYMLINKS | RESOLVE_NO_XDEV;
    return Descriptor(static_cast<int>(syscall(SYS_openat2, parent, path, &how, sizeof(how))));
#endif
}

struct Location {
    Descriptor parent;
    std::string leaf;
    explicit Location(const Root& root, const V& path) {
        std::string dir = ".";
        if (!root.selected.empty()) {
            require(path.kind == Kind::unit && path.scalar() && !path.form, "expected the selected file");
            leaf = root.selected;
        } else if (path.kind != Kind::unit) {
            const auto parts = path_parts(path);
            for (size_t i = 0; i + 1 < parts.size(); ++i)
                dir += "/" + parts[i];
            leaf = parts.back();
        }
        parent = beneath(root.directory.fd, dir.c_str(), directory_flags);
    }
    explicit operator bool() const {
        return parent && !leaf.empty();
    }
    const char* name() const {
        return leaf.empty() ? "." : leaf.c_str();
    }
    Descriptor open(int flags, unsigned mode = 0) const {
        return parent ? beneath(parent.fd, name(), flags, mode) : Descriptor{};
    }
    // A regular file is selected before requesting data access. This
    // avoids opening pipes, terminals or devices supplied in place of it.
    Descriptor regular(int flags) const {
#ifdef __APPLE__
        struct stat before{}, after{};
        if (!attributes(before) || !S_ISREG(before.st_mode))
            return {};
        auto file = open(flags | O_NONBLOCK | O_NOCTTY);
        if (!file || fstat(file.fd, &after) || !S_ISREG(after.st_mode) || before.st_ino != after.st_ino ||
            before.st_dev != after.st_dev)
            return {};
#else
        auto pin = open(O_PATH);
        struct stat st{};
        if (!pin || fstat(pin.fd, &st) || !S_ISREG(st.st_mode))
            return {};
        Descriptor file(::open(("/proc/self/fd/" + std::to_string(pin.fd)).c_str(), flags | O_CLOEXEC));
#endif
        // Cooperate with WithCreate across independent Hapanta processes.
        // Probe and release. On Darwin a retained whole-file lock can
        // conflict with our own OFD byte-range locks. WithCreate only
        // claims a newly created inode, never a later lock on this one.
        if (!file || flock(file.fd, LOCK_SH | LOCK_NB) || flock(file.fd, LOCK_UN))
            return {};
        return file;
    }
    bool attributes(struct stat& st) const {
        return parent && !fstatat(parent.fd, name(), &st, AT_SYMLINK_NOFOLLOW);
    }
    bool replaceable() const {
        struct stat st{};
        return *this && (attributes(st) ? S_ISREG(st.st_mode) : errno == ENOENT);
    }
};
inline std::string random_leaf(std::string prefix) {
    unsigned char salt[16];
#ifdef __APPLE__
    arc4random_buf(salt, sizeof(salt));
#else
    if (getrandom(salt, sizeof(salt), 0) != sizeof(salt))
        return {};
#endif
    for (auto v : salt) {
        prefix += "0123456789abcdef"[v >> 4];
        prefix += "0123456789abcdef"[v & 15];
    }
    return prefix;
}
} // namespace hap::rt::lib::rooted

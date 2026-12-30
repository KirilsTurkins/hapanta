#pragma once
#include "platform/posix/descriptor.hpp"
#include "standard/system/ipc.hpp"
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>

namespace hap::rt::lib::local {
// The public name selects a single per-user kernel object. The directory
// contains only socket names and lifetime metadata. Payloads stay in the
// kernel's socket buffers or anonymous/shared RAM.
using posix::Descriptor;
inline std::string directory() {
    return "/tmp/hapanta-ipc-" + std::to_string(geteuid());
}
inline Descriptor regular(const std::string& path, bool create) {
    Descriptor f(
        ::open(path.c_str(), O_CLOEXEC | O_NOFOLLOW | O_RDWR | O_NONBLOCK | (create ? O_CREAT : 0), 0600));
    struct stat s{};
    if (!f || fstat(f.fd, &s) || !S_ISREG(s.st_mode) || s.st_uid != geteuid() || s.st_nlink != 1 ||
        (s.st_mode & 0077))
        return {};
    return f;
}
// Serialize the lookup and removal of names, never a user callback or
// transfer. The lock is also released by the OS on abnormal termination.
struct DirectoryLock {
    Descriptor guard;
    bool acquire() {
        auto base = directory();
        if (mkdir(base.c_str(), 0700) && errno != EEXIST)
            return false;
        struct stat st{};
        if (lstat(base.c_str(), &st) || !S_ISDIR(st.st_mode) || st.st_uid != geteuid() || (st.st_mode & 0077))
            return false;
        guard = regular(base + "/.gate", true);
        if (!guard)
            return false;
        for (int retry = 0; retry < 250; ++retry) {
            if (!flock(guard.fd, LOCK_EX | LOCK_NB))
                return true;
            if (errno != EINTR && errno != EWOULDBLOCK)
                return false;
            poll(nullptr, 0, 1);
        }
        return false;
    }
};
enum class Lock { granted, held, failed };
inline Lock lock(int fd, off_t slot, short type) {
    struct flock entry{};
    entry.l_start = slot;
    entry.l_len = 1;
    entry.l_whence = SEEK_SET;
    entry.l_type = type;
    int result;
    do
        result = fcntl(fd, F_OFD_SETLK, &entry);
    while (result < 0 && errno == EINTR);
    if (!result)
        return Lock::granted;
    return errno == EAGAIN || errno == EACCES ? Lock::held : Lock::failed;
}
inline bool discard_socket(const std::string& address) {
    struct stat st{};
    if (lstat(address.c_str(), &st))
        return errno == ENOENT;
    return S_ISSOCK(st.st_mode) && st.st_uid == geteuid() && !unlink(address.c_str());
}
struct Registration {
    Descriptor state;
    std::string path, address, region;
    bool owner = false;
    // Byte 0 is held in shared mode by every live handle. The first
    // exclusive lock distinguishes stale metadata from a live object.
    Lock lookup(const LocalEndpoint& endpoint, bool create) {
        auto base = directory() + "/";
        auto prefix = endpoint.kind + "-";
        path = base + "." + prefix + endpoint.name;
        state = regular(path, create);
        struct stat st{};
        if (!state || fstat(state.fd, &st))
            return Lock::failed;
        if (endpoint.kind == "shared") {
            // Darwin limits a POSIX shm name to 31 characters. The live
            // metadata inode gives a unique suffix without truncating names.
            char label[32]{};
            std::snprintf(label, sizeof(label), "/hp.%x.%llx", static_cast<unsigned>(geteuid()),
                          static_cast<unsigned long long>(st.st_ino));
            region = label;
        } else if (endpoint.kind != "semaphore") {
            address = base + prefix + endpoint.name;
            if (address.size() >= sizeof(sockaddr_un::sun_path))
                address = base + prefix + "." + std::to_string(st.st_ino);
        }
        auto result = lock(state.fd, 0, F_WRLCK);
        if (result == Lock::failed)
            return result;
        owner = true;
        if (result == Lock::granted) {
            if (!region.empty() && shm_unlink(region.c_str()) && errno != ENOENT)
                return Lock::failed;
            if (!address.empty() && !discard_socket(address))
                return Lock::failed;
        }
        return lock(state.fd, 0, F_RDLCK) == Lock::granted ? result : Lock::failed;
    }
    bool close() {
        if (!std::exchange(owner, false))
            return state.close();
        DirectoryLock guard;
        if (!guard.acquire()) {
            state.close();
            return false;
        }
        bool ok = true;
        auto last = lock(state.fd, 0, F_WRLCK);
        if (last == Lock::granted) {
            if (!address.empty())
                ok = discard_socket(address);
            if (!region.empty() && shm_unlink(region.c_str()) && errno != ENOENT)
                ok = false;
            if (ok && unlink(path.c_str()))
                ok = false;
        }
        return state.close() && ok && last != Lock::failed;
    }
    ~Registration() {
        close();
    }
};
inline bool configure(int fd) {
    if (fd < 0 || fcntl(fd, F_SETFD, FD_CLOEXEC) < 0 || fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
        return false;
#ifdef __APPLE__
    int yes = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof(yes)))
        return false;
#endif
    return true;
}
inline Descriptor endpoint(const std::string& path, bool server, bool messages) {
    if (path.empty() || path.size() >= sizeof(sockaddr_un::sun_path))
        return {};
    auto type = messages ? SOCK_DGRAM : SOCK_STREAM;
#ifndef __APPLE__
    type = static_cast<decltype(type)>(type | SOCK_CLOEXEC | SOCK_NONBLOCK);
#endif
    Descriptor object(socket(AF_UNIX, type, 0));
    if (!configure(object.fd))
        return {};
    sockaddr_un to{};
    to.sun_family = AF_UNIX;
    auto length = static_cast<socklen_t>(offsetof(sockaddr_un, sun_path) + path.size() + 1);
#ifdef __APPLE__
    to.sun_len = static_cast<uint8_t>(length);
#endif
    std::memcpy(to.sun_path, path.c_str(), path.size() + 1);
    auto address = reinterpret_cast<sockaddr*>(&to);
    if (server) {
        if (bind(object.fd, address, length) || (!messages && listen(object.fd, 1)))
            return {};
    } else if (connect(object.fd, address, length))
        return {};
    return object;
}
} // namespace hap::rt::lib::local

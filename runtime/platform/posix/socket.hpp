#pragma once
#include "standard/network/socket_address.hpp"
#include "platform/posix/descriptor.hpp"
#include "platform/posix/ready.hpp"
#include <arpa/inet.h>
#include <fcntl.h>
#include <future>
#include <ifaddrs.h>
#include <net/if.h>
#include <sys/stat.h>
#include <thread>

namespace hap::rt::lib::net::platform {
using namespace std::chrono;
inline constexpr Handle bad_socket = -1;
inline constexpr int write_side = SHUT_WR;
inline void sockets() {}
inline bool again() {
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
}
inline bool connecting() {
    return errno == EINPROGRESS || errno == EALREADY || again();
}
inline bool oversized() {
    return errno == EMSGSIZE;
}

inline std::vector<Address> lookup(const std::string& host) {
    // POSIX getaddrinfo may block past the request's deadline. A query
    // owns its name and results, never a request, grant or runtime thread.
    // Bound the number of outstanding lookups, including abandoned ones.
    static std::atomic_uint outstanding{};
    std::packaged_task<std::vector<Address>()> query([host] {
        struct Slot {
            ~Slot() {
                outstanding.fetch_sub(1);
            }
        } slot;
        addrinfo hint{};
        hint.ai_socktype = SOCK_STREAM;
        hint.ai_protocol = IPPROTO_TCP;
        addrinfo* first = nullptr;
        int code = getaddrinfo(host.c_str(), nullptr, &hint, &first);
        if (code)
            throw Error(code == EAI_NONAME ? "notFound" : "unavailable");
        std::unique_ptr<addrinfo, decltype(&freeaddrinfo)> records(first, freeaddrinfo);
        return collect(first);
    });
    auto result = query.get_future();
    if (outstanding.fetch_add(1) >= 16) {
        outstanding.fetch_sub(1);
        throw Error("busy");
    }
    try {
        std::thread(std::move(query)).detach();
    } catch (...) {
        outstanding.fetch_sub(1);
        throw;
    }
    auto due = std::min(context.deadline, Monotonic::now() + seconds(5));
    while (result.wait_for(milliseconds(15)) != std::future_status::ready) {
        context.poll();
        if (Monotonic::now() >= due)
            throw Error("timeout");
    }
    return result.get();
}

struct Socket : posix::Descriptor {
    explicit Socket(int value) : posix::Descriptor(value) {
        if (fd < 0 || fcntl(fd, F_SETFD, FD_CLOEXEC) < 0 || fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
            throw Error();
#ifdef __APPLE__
        int yes = 1;
        if (setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof(yes)))
            throw Error();
#endif
    }
    bool poll(short events, Monotonic::time_point end, Channel* control = nullptr) const {
        for (;;) {
            if (control && !control->connected())
                return false;
            auto due = control ? std::min(end, Monotonic::now() + milliseconds(20)) : end;
            auto result = posix::ready(fd, events, due);
            if (result < 0)
                throw Error();
            if (result > 0)
                return !control || control->connected();
            if (Monotonic::now() >= end)
                return false;
        }
    }
};
inline Handle socket_fd(int family, int kind, int protocol) {
#ifndef __APPLE__
    kind |= SOCK_CLOEXEC | SOCK_NONBLOCK;
#endif
    return ::socket(family, kind, protocol);
}
inline Handle create_socket(int family) {
    return socket_fd(family, SOCK_STREAM, family == AF_UNIX ? 0 : IPPROTO_TCP);
}
inline Handle create_datagram(int family) {
    return socket_fd(family, SOCK_DGRAM, IPPROTO_UDP);
}
inline Handle incoming(Handle fd) {
#ifdef __APPLE__
    return ::accept(fd, nullptr, nullptr);
#else
    return ::accept4(fd, nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK);
#endif
}
inline void exclusive(Handle fd) {
    // Permit rebinding after TIME_WAIT. SO_REUSEPORT is deliberately absent.
    int yes = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)))
        throw Error("bindFailed");
}
struct Receiver {
    Handle fd;
    explicit Receiver(Handle value) : fd(value) {}
    std::string read(size_t limit) {
        auto deadline = std::min(context.deadline, Monotonic::now() + seconds(30));
        std::string data(std::min<size_t>(limit, 65536), 0);
        for (;;) {
            context.poll();
            auto n = recv(fd, data.data(), data.size(), 0);
            if (n >= 0) {
                data.resize(static_cast<size_t>(n));
                return data;
            }
            if (!again())
                throw Error("readFailed");
            int state = posix::ready(fd, POLLIN, deadline);
            // An expired request cancels the enclosing connection scope.
            // Only our independent read timeout is a stream failure.
            context.poll();
            if (state <= 0)
                throw Error(state ? "readFailed" : "timeout");
        }
    }
};
inline int receive(Handle fd, std::string& data, Address& sender) {
    iovec iov{data.data(), data.size()};
    msghdr record{};
    record.msg_iov = &iov;
    record.msg_iovlen = 1;
    record.msg_name = sender.get();
    record.msg_namelen = sender.size;
    auto size = recvmsg(fd, &record, 0);
    if (size < 0)
        return -1;
    if (record.msg_flags & MSG_TRUNC) {
        errno = EMSGSIZE;
        return -1;
    }
    sender.size = record.msg_namelen;
    return static_cast<int>(size);
}
inline uint32_t interface_address(uint32_t index) {
    if (!index)
        return INADDR_ANY;
    ifaddrs* list = nullptr;
    if (getifaddrs(&list))
        throw Error();
    std::unique_ptr<ifaddrs, decltype(&freeifaddrs)> guard(list, freeifaddrs);
    for (auto* row = list; row; row = row->ifa_next) {
        if (row->ifa_addr && row->ifa_addr->sa_family == AF_INET && row->ifa_name &&
            if_nametoindex(row->ifa_name) == index)
            return reinterpret_cast<sockaddr_in*>(row->ifa_addr)->sin_addr.s_addr;
    }
    throw Error("invalidAddress");
}
inline void hops(Handle fd, bool v4, uint32_t value) {
    auto ttl = static_cast<unsigned char>(value);
    if (v4 ? setsockopt(fd, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof(ttl))
           : setsockopt(fd, IPPROTO_IPV6, IPV6_MULTICAST_HOPS, &value, sizeof(value)))
        throw Error();
}
struct LocalBinding {
    posix::Descriptor dir;
    std::string leaf;
    struct stat bound{};
    explicit operator bool() const {
        return bool(dir);
    }
    void capture(const std::string& path) {
        auto last = path.rfind('/');
        if (last == path.npos)
            throw Error("bindFailed");
        leaf = path.substr(last + 1);
        auto parent = last ? path.substr(0, last) : "/";
        posix::Descriptor location(::open(parent.c_str(), O_DIRECTORY | O_CLOEXEC | O_RDONLY));
        if (!location || fstatat(location.fd, leaf.c_str(), &bound, AT_SYMLINK_NOFOLLOW) ||
            !S_ISSOCK(bound.st_mode) || bound.st_uid != geteuid())
            throw Error("bindFailed");
        dir = std::move(location);
    }
    ~LocalBinding() {
        struct stat st{};
        if (dir && !fstatat(dir.fd, leaf.c_str(), &st, AT_SYMLINK_NOFOLLOW) && S_ISSOCK(st.st_mode) &&
            st.st_dev == bound.st_dev && st.st_ino == bound.st_ino)
            unlinkat(dir.fd, leaf.c_str(), 0);
    }
};
V ping(const Endpoint& peer, std::string_view data);
} // namespace hap::rt::lib::net::platform

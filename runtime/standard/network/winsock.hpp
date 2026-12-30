#pragma once
#include "standard/network/socket_address.hpp"
#include <iphlpapi.h>
#include <icmpapi.h>
#pragma comment(lib, "iphlpapi.lib")
#include "standard/desktop/windows.hpp"
#pragma comment(lib, "ws2_32.lib")
namespace hap::rt::lib::net::platform {
using namespace std::chrono;
inline constexpr Handle bad_socket = INVALID_SOCKET;
inline constexpr int write_side = SD_SEND;
inline void sockets() {
    struct Service {
        Service() {
            WSADATA data{};
            if (WSAStartup(MAKEWORD(2, 2), &data))
                throw Error();
        }
        ~Service() {
            WSACleanup();
        }
    };
    static Service service;
}

inline std::vector<Address> lookup(const std::string& host) {
    ADDRINFOEXW hint{};
    hint.ai_socktype = SOCK_STREAM;
    hint.ai_protocol = IPPROTO_TCP;
    struct Results {
        ADDRINFOEXW* first{};
        ~Results() {
            if (first)
                FreeAddrInfoExW(first);
        }
    } addresses;
    OVERLAPPED operation{};
    NativeHandle event(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    if (!event)
        throw Error();
    operation.hEvent = event.value;
    HANDLE token{};
    auto query = wide(host);
    auto rc = GetAddrInfoExW(query.c_str(), nullptr, NS_DNS, nullptr, &hint, &addresses.first, nullptr,
                             &operation, nullptr, &token);
    if (rc == WSA_IO_PENDING) {
        auto due = std::min(context.deadline, Monotonic::now() + seconds(5));
        while (WaitForSingleObject(event.value, 15) != WAIT_OBJECT_0) {
            if (context.stop.stop_requested() || Monotonic::now() >= due) {
                GetAddrInfoExCancel(&token);
                WaitForSingleObject(event.value, INFINITE);
                context.poll();
                throw Error("timeout");
            }
        }
        rc = GetAddrInfoExOverlappedResult(&operation);
    }
    if (rc)
        throw Error(rc == WSAHOST_NOT_FOUND ? "notFound" : "unavailable");

    return collect(addresses.first);
}
struct Socket {
    SOCKET fd = INVALID_SOCKET;
    explicit Socket(SOCKET value) : fd(value) {
        if (fd == INVALID_SOCKET)
            throw Error();
        u_long on = 1;
        if (ioctlsocket(fd, FIONBIO, &on)) {
            closesocket(fd);
            fd = INVALID_SOCKET;
            throw Error();
        }
    }
    Socket(const Socket&) = delete;
    ~Socket() {
        if (fd != INVALID_SOCKET)
            closesocket(fd);
    }
    bool poll(short events, Monotonic::time_point end, Channel* control = nullptr) const {
        do {
            context.poll();
            if (control && !control->connected())
                return false;
            WSAPOLLFD interest{fd, events, 0};
            auto remain = ceil<milliseconds>(end - Monotonic::now()).count();
            auto rc = WSAPoll(&interest, 1, static_cast<int>(std::clamp<int64_t>(remain, 0, 20)));
            if (rc < 0)
                throw Error();
            if (rc)
                return !control || control->connected();
        } while (Monotonic::now() < end);
        return false;
    }
};
inline SOCKET create_socket(int family) {
    sockets();
    return WSASocketW(family, SOCK_STREAM, family == AF_UNIX ? 0 : IPPROTO_TCP, nullptr, 0,
                      WSA_FLAG_NO_HANDLE_INHERIT | WSA_FLAG_OVERLAPPED);
}
// A stream has one outstanding read at most. Keep its transfer buffer
// and event on the connection so a pending receive survives stack
// unwinding. The reader lock serializes submissions and completions.
class Receiver {
    SOCKET socket;
    WSAOVERLAPPED job{};
    std::unique_ptr<char[]> buffer;
    size_t capacity = 0;
    bool pending = false;

  public:
    explicit Receiver(SOCKET fd) : socket(fd) {}
    Receiver(const Receiver&) = delete;
    ~Receiver() {
        if (pending) {
            // The connection's last owner is leaving. Wait for the
            // operation to settle before releasing its OVERLAPPED or
            // buffer, even if cancellation raced with a normal reply.
            shutdown(socket, SD_BOTH);
            CancelIoEx(reinterpret_cast<HANDLE>(socket), &job);
            DWORD count = 0, flags = 0;
            WSAGetOverlappedResult(socket, &job, &count, TRUE, &flags);
        }
        if (job.hEvent)
            WSACloseEvent(job.hEvent);
    }
    std::string read(size_t limit) {
        context.poll();
        if (pending)
            throw Error("readFailed");
        const auto size = std::min<size_t>(limit, 65536);
        if (size > capacity) {
            buffer = std::make_unique_for_overwrite<char[]>(size);
            capacity = size;
        }
        auto event = job.hEvent ? job.hEvent : WSACreateEvent();
        if (!event)
            throw Error("readFailed");
        job = {};
        job.hEvent = event;
        WSABUF block{static_cast<ULONG>(size), buffer.get()};
        DWORD flags = 0, count = 0;
        if (WSARecv(socket, &block, 1, nullptr, &flags, &job, nullptr) == SOCKET_ERROR) {
            if (WSAGetLastError() != WSA_IO_PENDING)
                throw Error("readFailed");
            pending = true;
            const auto deadline = std::min(context.deadline, Monotonic::now() + seconds(30));
            for (;;) {
                auto delay = ceil<milliseconds>(deadline - Monotonic::now()).count();
                auto status =
                    WaitForSingleObject(event, static_cast<DWORD>(std::clamp<int64_t>(delay, 0, 20)));
                if (status == WAIT_OBJECT_0)
                    break;
                if (status != WAIT_TIMEOUT)
                    throw Error("readFailed");
                context.poll();
                if (Monotonic::now() >= deadline)
                    throw Error("timeout");
            }
        }
        if (!WSAGetOverlappedResult(socket, &job, &count, FALSE, &flags))
            throw Error("readFailed");
        pending = false;
        return {buffer.get(), count};
    }
};

inline Handle create_datagram(int family) {
    return WSASocketW(family, SOCK_DGRAM, IPPROTO_UDP, nullptr, 0,
                      WSA_FLAG_NO_HANDLE_INHERIT | WSA_FLAG_OVERLAPPED);
}
inline bool again() {
    return WSAGetLastError() == WSAEWOULDBLOCK;
}
inline bool connecting() {
    return again();
}
inline bool oversized() {
    return WSAGetLastError() == WSAEMSGSIZE;
}
inline int receive(Handle fd, std::string& data, Address& sender) {
    return recvfrom(fd, data.data(), static_cast<int>(data.size()), 0, sender.get(), &sender.size);
}
inline Handle incoming(Handle fd) {
    auto link = ::accept(fd, nullptr, nullptr);
    if (link != bad_socket && !SetHandleInformation(reinterpret_cast<HANDLE>(link), HANDLE_FLAG_INHERIT, 0)) {
        closesocket(link);
        throw Error();
    }
    return link;
}
inline void exclusive(Handle fd) {
    int yes = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&yes), sizeof(yes)))
        throw Error("bindFailed");
}
inline uint32_t interface_address(uint32_t index) {
    return htonl(index);
}
inline void hops(Handle fd, bool v4, uint32_t value) {
    if (setsockopt(fd, v4 ? IPPROTO_IP : IPPROTO_IPV6, v4 ? IP_MULTICAST_TTL : IPV6_MULTICAST_HOPS,
                   reinterpret_cast<const char*>(&value), sizeof(value)))
        throw Error();
}
// Hold the identity of our bound socket. Never unlink a path by name on exit.
struct LocalBinding {
    NativeHandle file;
    explicit operator bool() const {
        return bool(file);
    }
    void capture(const std::string& path) {
        NativeHandle handle(CreateFileW(wide(path).c_str(), DELETE | FILE_READ_ATTRIBUTES,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                        OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        FILE_ATTRIBUTE_TAG_INFO info{};
        if (!handle ||
            !GetFileInformationByHandleEx(handle.value, FileAttributeTagInfo, &info, sizeof(info)) ||
            info.ReparseTag != IO_REPARSE_TAG_AF_UNIX)
            throw Error("bindFailed");
        file = std::move(handle);
    }
    ~LocalBinding() {
        if (file) {
            FILE_DISPOSITION_INFO info{TRUE};
            SetFileInformationByHandle(file.value, FileDispositionInfo, &info, sizeof(info));
        }
    }
};

// The grant selects exactly one unicast literal. Windows owns ICMP
// identifiers and sequences, and never lends the program a raw socket.
inline V ping(const Endpoint& peer, std::string_view data) {
    sockets();
    auto ip = literal(peer.host);
    if (!ip)
        return outcome("invalidAddress");
    if (data.size() > 1024)
        return outcome("limit");
    const auto remaining = duration_cast<milliseconds>(context.deadline - Monotonic::now()).count();
    if (remaining <= 0)
        return outcome("timeout");
    auto timeout = static_cast<DWORD>(std::min<int64_t>(remaining, 5000));
    bool v4 = ip->family() == AF_INET;
    struct EchoHandle {
        HANDLE value;
        ~EchoHandle() {
            if (value != INVALID_HANDLE_VALUE)
                IcmpCloseHandle(value);
        }
    } handle{v4 ? IcmpCreateFile() : Icmp6CreateFile()};
    if (handle.value == INVALID_HANDLE_VALUE)
        throw Error();
    alignas(ICMP_ECHO_REPLY) char buffer[1280]{};
    auto size = static_cast<WORD>(data.size());
    auto body = const_cast<char*>(data.data());
    DWORD received, status, elapsed;
    if (v4) {
        auto address = reinterpret_cast<sockaddr_in*>(&ip->raw)->sin_addr.s_addr;
        if (ntohl(address) >= 0xe0000000U || address == 0)
            return outcome("invalidAddress");
        received = IcmpSendEcho(handle.value, address, body, size, nullptr, buffer, sizeof(buffer), timeout);
        auto reply = reinterpret_cast<const ICMP_ECHO_REPLY*>(buffer);
        status = reply->Status;
        elapsed = reply->RoundTripTime;
    } else {
        sockaddr_in6 local{};
        local.sin6_family = AF_INET6;
        auto remote = reinterpret_cast<sockaddr_in6*>(&ip->raw);
        if (IN6_IS_ADDR_MULTICAST(&remote->sin6_addr) || IN6_IS_ADDR_UNSPECIFIED(&remote->sin6_addr) ||
            IN6_IS_ADDR_V4MAPPED(&remote->sin6_addr))
            return outcome("invalidAddress");
        received = Icmp6SendEcho2(handle.value, nullptr, nullptr, nullptr, &local, remote, body, size,
                                  nullptr, buffer, sizeof(buffer), timeout);
        auto reply = reinterpret_cast<const ICMPV6_ECHO_REPLY*>(buffer);
        status = reply->Status;
        elapsed = reply->RoundTripTime;
    }
    if (!received)
        status = GetLastError();
    context.poll();
    if (status == IP_REQ_TIMED_OUT)
        return outcome("timeout");
    if (!received || status != IP_SUCCESS)
        return tag("unreachable", natural(status));
    return tag("reply", record({{"address", ip->describe()}, {"ms", natural(elapsed)}}));
}

} // namespace hap::rt::lib::net::platform

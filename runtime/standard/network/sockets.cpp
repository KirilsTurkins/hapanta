#ifdef _WIN32
#include "standard/network/winsock.hpp"
#else
#include "platform/posix/socket.hpp"
#endif
#include "standard/data/exports.hpp"
#include "standard/data/unicode.hpp"
#include "standard/security/grant.hpp"
#include <charconv>
#include <set>
namespace hap::rt::lib::net {
using namespace std::chrono;
using namespace platform;
namespace {
std::vector<Address> resolve(const std::string& host) {
    sockets();
    if (auto ip = literal(host))
        return {*ip};
    // A localhost grant can never resolve off-host. Prefer the same
    // loopback family used by the local listener, with IPv6 as fallback.
    if (lower_ascii(host) == "localhost")
        return {*literal("127.0.0.1"), *literal("::1")};
    if (!dns_name(host))
        throw Error("invalidAddress");
    return lookup(host);
}
struct Connection final : Channel {
    Socket socket;
    Receiver receiver;
    std::mutex input, output;
    explicit Connection(Handle fd, bool local = false) : socket(fd), receiver(fd) {
        if (local)
            return;
        // A request/reply protocol may have another short write ready
        // before the peer sends its delayed acknowledgement.
        const int yes = 1;
        if (setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&yes), sizeof(yes)))
            throw Error();
    }
    std::string peer() override {
        Address addr;
        addr.size = sizeof(addr.raw);
        if (getpeername(socket.fd, addr.get(), &addr.size))
            throw Error();
        char name[NI_MAXHOST]{};
        if (getnameinfo(addr.get(), addr.size, name, sizeof(name), nullptr, 0, NI_NUMERICHOST))
            throw Error();
        return name;
    }
    bool connected() override {
        char c;
        auto n = recv(socket.fd, &c, 1, MSG_PEEK);
        return n > 0 || (n < 0 && again());
    }
    std::string read(size_t limit) override {
        std::unique_lock lock(input, std::try_to_lock);
        require(lock.owns_lock() && limit, "a socket accepts one reader at a time");
        return receiver.read(limit);
    }
    void write(std::string_view data) override {
        std::unique_lock lock(output, std::try_to_lock);
        require(lock.owns_lock(), "a socket accepts one writer at a time");
        size_t sent = 0;
        auto due = Monotonic::now() + seconds(30);
        while (!data.empty()) {
            context.poll();
            auto n = send(socket.fd, data.data(), static_cast<int>(std::min<size_t>(data.size(), 65536)), 0);
            if (n > 0) {
                sent += n;
                data.remove_prefix(n);
                continue;
            }
            if (n == 0 || !again())
                throw Error("writeFailed", sent);
            if (!socket.poll(POLLWRNORM, due))
                throw Error("timeout", sent);
        }
    }
    void finish() override {
        shutdown(socket.fd, write_side);
    }
};

struct Listen final : Listener {
    LocalBinding binding;
    Socket socket;
    explicit Listen(Handle fd) : socket(fd) {}
    Link accept(milliseconds wait) override {
        if (!socket.poll(POLLRDNORM, Monotonic::now() + wait))
            return {};
        auto fd = incoming(socket.fd);
        if (fd == bad_socket && again())
            return {};
        if (fd == bad_socket)
            throw Error();

        return std::make_shared<Connection>(fd, bool(binding));
    }
};
struct Resolver final : Opaque {
    std::string name;
};
} // namespace
std::string Endpoint::authority() const {
    return (host.find(':') != host.npos ? "[" + host + "]" : host) + ":" + std::to_string(port);
}
bool Endpoint::local() const {
    return host == "localhost" || host == "127.0.0.1" || host == "::1";
}
Settings settings(std::string& base) {
    Settings options;
    auto first = base.find(';');
    size_t i = first;
    while (i != base.npos) {
        auto stop = base.find(';', i + 1);
        auto piece = base.substr(i + 1, stop - i - 1);
        auto eq = piece.find('=');
        require(eq != piece.npos && eq && eq + 1 < piece.size(), "expected key=value");
        require(options.emplace(piece.substr(0, eq), piece.substr(eq + 1)).second,
                "duplicate transport option");
        i = stop;
    }
    base.resize(std::min(first, base.size()));
    return options;
}
size_t bound(const Settings& data, std::string_view key, size_t fallback, size_t minimum, size_t maximum) {
    auto entry = data.find(key);
    if (entry == data.end())
        return fallback;
    auto& s = entry->second;
    size_t value = 0;
    auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), value);
    require(error == std::errc{} && end == s.data() + s.size() && value >= minimum && value <= maximum,
            "transport configuration outside limits");
    return value;
}
Endpoint endpoint(std::string_view input, uint16_t default_port, bool dynamic) {
    std::string_view host, service;
    if (input.starts_with("[")) {
        auto end = input.find(']');
        require(end != input.npos, "unterminated IP literal");
        host = input.substr(1, end - 1);
        auto ip = literal(std::string(host));
        require(ip && ip->family() == AF_INET6, "expected an IPv6 literal");
        service = input.substr(end + 1);
    } else {
        auto sep = input.find(':');
        host = input.substr(0, sep);
        if (sep != input.npos)
            service = input.substr(sep);
    }
    auto name = lower_ascii(std::string(host));
    require(literal(name) || dns_name(name), "invalid host");
    uint16_t port = default_port;
    if (!service.empty()) {
        require(service.front() == ':' && service.size() >= 2, "missing port");
        auto [p, error] = std::from_chars(service.data() + 1, service.data() + service.size(), port);
        require(error == std::errc{} && p == service.data() + service.size(), "invalid port");
    }
    require(port || (dynamic && service == ":0"), "expected a nonzero port");
    return {name, port};
}

V echo(const Endpoint& peer, std::string_view data) {
    return ping(peer, data);
}
// Both a one-shot destination and an explicitly authorized send on a
// bound socket use the same multicast and broadcast controls.
static void configure_destination(Handle fd, Address& ip, const Endpoint& peer,
                                  const DatagramOptions& options) {
    const bool v4 = ip.family() == AF_INET;
    if (v4 && options.interface_index > 0xffffff)
        throw Error("invalidAddress");
    const bool multicast = ip.multicast();
    if (!multicast && options.hops)
        throw Error("invalidAddress");
    if (options.broadcast) {
        if (!v4 || multicast || !literal(peer.host) || options.interface_index)
            throw Error("invalidAddress");
        const int yes = 1;
        if (setsockopt(fd, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&yes), sizeof(yes)))
            throw Error();
    }
    if (multicast) {
        auto option = [&](int key, uint32_t value) {
            if (setsockopt(fd, v4 ? IPPROTO_IP : IPPROTO_IPV6, key, reinterpret_cast<const char*>(&value),
                           sizeof(value)))
                throw Error();
        };

        if (options.hops)
            hops(fd, v4, static_cast<uint32_t>(options.hops));
        else if (peer.port == 5353 && (peer.host == "224.0.0.251" || peer.host == "ff02::fb"))
            hops(fd, v4, 255);
        if (options.interface_index) {
            auto index = static_cast<uint32_t>(options.interface_index);
            option(v4 ? IP_MULTICAST_IF : IPV6_MULTICAST_IF, v4 ? interface_address(index) : index);
            if (!v4)
                reinterpret_cast<sockaddr_in6*>(&ip.raw)->sin6_scope_id = index;
        }
    }
}
// Connected UDP pins both address and port for ordinary replies. A legacy
// mDNS question uses an ephemeral source port and receives unicast replies
// from responders on port 5353, never from the multicast address itself.
V datagram(const Endpoint& peer, std::string_view data, bool reply, size_t limit,
           const DatagramOptions& options) {
    auto addresses = resolve(peer.host);
    auto ip = addresses.front();
    ip.port(peer.port);
    bool v4 = ip.family() == AF_INET;
    if (data.size() > (v4 ? 65507u : 65527u))
        return outcome("limit");
    Socket sock(create_datagram(ip.family()));
    const auto fd = sock.fd;
    configure_destination(fd, ip, peer, options);
    const bool group_send = ip.multicast() || options.broadcast;
    if (!group_send && ::connect(fd, ip.get(), ip.size))
        throw Error();
    for (;;) {
        context.poll();
        auto n = sendto(fd, data.empty() ? "" : data.data(), static_cast<int>(data.size()), 0,
                        group_send ? ip.get() : nullptr, group_send ? ip.size : 0);
        if (n == static_cast<int>(data.size()))
            break;
        if (n >= 0 || !again())
            throw Error("writeFailed");
        if (!sock.poll(POLLWRNORM, context.deadline))
            throw Error("timeout");
    }
    if (!reply)
        return tag("sent", natural(data.size()));
    std::string buffer(std::min<size_t>(limit, 65535), 0);
    for (;;) {
        if (!sock.poll(POLLRDNORM, context.deadline))
            throw Error("timeout");
        Address sender;
        sender.size = sizeof(sender.raw);
        int n = receive(fd, buffer, sender);
        if (n < 0) {

            if (again())
                continue;
            throw Error(oversized() ? "limit" : "readFailed");
        }
        if (group_send && sender.port() != peer.port)
            continue;
        return tag("bytes", bytes(std::string_view(buffer).substr(0, n)));
    }
}
// Closing the scoped socket also drops any outstanding membership.
static void set_membership(Handle fd, int family, const DatagramOptions& options, bool join) {
    auto group = literal(options.group);
    if (!group || !group->multicast() || group->family() != family)
        throw Error("invalidAddress");
    auto index = static_cast<uint32_t>(options.interface_index);
    if (family == AF_INET) {
        if (index > 0xffffff)
            throw Error("invalidAddress");
        ip_mreq membership{};
        membership.imr_multiaddr = reinterpret_cast<sockaddr_in*>(&group->raw)->sin_addr;
        membership.imr_interface.s_addr = interface_address(index);
        if (setsockopt(fd, IPPROTO_IP, join ? IP_ADD_MEMBERSHIP : IP_DROP_MEMBERSHIP,
                       reinterpret_cast<const char*>(&membership), sizeof(membership)))
            throw Error(join ? "joinFailed" : "leaveFailed");
    } else {
        ipv6_mreq membership{};
        membership.ipv6mr_multiaddr = reinterpret_cast<sockaddr_in6*>(&group->raw)->sin6_addr;
        membership.ipv6mr_interface = index;
        if (setsockopt(fd, IPPROTO_IPV6, join ? IPV6_JOIN_GROUP : IPV6_LEAVE_GROUP,
                       reinterpret_cast<const char*>(&membership), sizeof(membership)))
            throw Error(join ? "joinFailed" : "leaveFailed");
    }
}
// DTLS and syslog pin one tuple. Public listeners instead lend one reply
// operation per datagram, permanently bound to that datagram's sender.
V with_datagrams(const Endpoint& endpoint, bool inbound, size_t limit, const V& callback, Site site,
                 const DatagramOptions* scoped, Link control) {
    sockets();
    const auto* listener = inbound ? scoped : nullptr;
    const bool transfer = !inbound && scoped;
    auto ip = inbound ? literal(endpoint.host) : std::optional(resolve(endpoint.host).front());
    require(ip.has_value(), "UDP listeners require a numeric address");
    ip->port(endpoint.port);
    struct Peer {
        Socket socket;
        Borrow replies;
        Link control;
        size_t read, written;
        bool connected, joined = false;
        std::mutex guard, writing;
        Peer(int family, size_t budget, bool client)
            : socket(create_datagram(family)), read(budget), written(budget), connected(client) {}
        V interrupted() const {
            return outcome(control && !control->connected() ? "closed" : "timeout");
        }
    };
    auto peer = std::make_shared<Peer>(ip->family(), limit, !inbound && !transfer);
    peer->control = std::move(control);
    auto fd = peer->socket.fd;
    // A grant can explicitly opt a multicast receiver into a shared port.
    if (listener && listener->share) {
        const int yes = 1;
        if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes)))
            throw Error("bindFailed");
#ifdef __APPLE__
        // Darwin requires every subscriber to opt in before two sockets
        // can bind the same wildcard address and multicast port.
        if (setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &yes, sizeof(yes)))
            throw Error("bindFailed");
#endif
    }
    if (!transfer && (inbound ? ::bind(fd, ip->get(), ip->size) : ::connect(fd, ip->get(), ip->size)))
        throw Error();
    if (listener && !listener->group.empty()) {
        set_membership(fd, ip->family(), *listener, true);
        peer->joined = true;
    }
    std::optional<Address> destination;
    if (listener && listener->destination.port) {
        destination = literal(listener->destination.host);
        if (!destination || destination->family() != ip->family())
            throw Error("invalidAddress");
        destination->port(listener->destination.port);
        configure_destination(fd, *destination, listener->destination, *listener);
    }
    Borrow scope;
    // Revoke replies at callback exit even if an in-flight call still holds the peer.
    peer->replies.life = scope.life;
    const auto weak = std::weak_ptr(peer);
    auto send_to = [weak, initial = *ip, transfer, multi = bool(listener)](const Address* to, P right) {
        auto p = weak.lock();
        require(p && right, "closed UDP peer");
        auto data = octet_view(*right);
        // A listener can send while another task waits for input. Only
        // single-peer sessions need to synchronize endpoint selection.
        std::lock_guard lock(multi ? p->writing : p->guard);
        if (p->control && !p->control->connected())
            return outcome("closed");
        if (transfer && !p->connected)
            to = &initial;
        if (!to && !p->connected)
            return outcome("denied");
        if (data.size() > p->written || data.size() > (initial.family() == AF_INET ? 65507u : 65527u))
            return outcome("limit");
        for (;;) {
            context.poll();
            auto n = sendto(p->socket.fd, data.empty() ? "" : data.data(), static_cast<int>(data.size()), 0,
                            to ? reinterpret_cast<const sockaddr*>(&to->raw) : nullptr, to ? to->size : 0);
            if (n == static_cast<int>(data.size())) {
                p->written -= n;
                return tag("sent", natural(n));
            }
            if (n >= 0 || !again())
                return outcome("writeFailed");
            if (!p->socket.poll(POLLWRNORM, context.deadline, p->control.get()))
                return p->interrupted();
        }
    };
    auto receive =
        scope.verb([weak, send_to, initial = *ip, transfer, multi = bool(listener)](P, P options, Site) {
            auto p = weak.lock();
            require(bool(p), "closed UDP peer");
            // A protocol retransmission timer can shorten this read only.
            auto deadline = context.deadline;
            if (options && has(*options, "timeoutMs")) {
                auto ms = count(field(*options, "timeoutMs"));
                if (ms > 300000)
                    return outcome("limit");
                deadline = std::min(deadline, Monotonic::now() + milliseconds(ms));
            }
            std::lock_guard lock(p->guard);
            auto capacity = std::min<size_t>(p->read, 65535);
            if (multi && options && has(*options, "bytes"))
                capacity = std::min(capacity, count(field(*options, "bytes")));
            std::string buffer(capacity, 0);
            if (buffer.empty())
                return outcome("limit");
            for (;;) {
                if (!p->socket.poll(POLLRDNORM, deadline, p->control.get()))
                    return p->interrupted();
                Address sender;
                sender.size = sizeof(sender.raw);
                auto n = net::platform::receive(p->socket.fd, buffer, sender);
                if (n < 0) {

                    if (again())
                        continue;
                    return outcome(oversized() ? "limit" : "readFailed");
                }
                // TFTP allocates a different server port on the first reply.
                // Only the granted address may select it, once for this socket.
                if (transfer && !p->connected) {
                    Address check = sender;
                    check.port(initial.port());
                    if (!sender.port() || check.size != initial.size ||
                        std::memcmp(&check.raw, &initial.raw, initial.size))
                        continue;
                }
                p->read -= n;
                auto payload = bytes(std::string_view(buffer).substr(0, n));
                if (multi) {
                    auto reply = p->replies.verb(
                        [sender, send_to](P, P data, Site) { return send_to(&sender, data); });
                    auto index = sender.family() == AF_INET6
                                     ? reinterpret_cast<const sockaddr_in6*>(&sender.raw)->sin6_scope_id
                                     : 0;
                    return tag("datagram", record({{"payload", payload},
                                                   {"address", sender.describe()},
                                                   {"port", natural(sender.port())},
                                                   {"scopeId", natural(index)},
                                                   {"reply", reply}}));
                }
                if (!p->connected && ::connect(p->socket.fd, sender.get(), sender.size))
                    return outcome("unavailable");
                p->connected = true;
                return tag("bytes", payload);
            }
        });
    if (listener) {
        if (getsockname(fd, ip->get(), &ip->size))
            throw Error("bindFailed");
        auto send = scope.verb([send_to, destination](P, P data, Site) {
            if (!destination)
                return outcome("denied");
            return send_to(&*destination, data);
        });
        auto membership = scope.verb([weak, family = ip->family(), options = *listener](P, P state, Site) {
            if (options.group.empty())
                return outcome("denied");
            auto p = weak.lock();
            require(p && state, "closed UDP peer");
            const auto join = truth(*state);
            std::lock_guard lock(p->writing);
            if (p->joined == join)
                return tag("changed", flag(false));
            try {
                set_membership(p->socket.fd, family, options, join);
            } catch (const Error&) {
                return outcome(join ? "joinFailed" : "leaveFailed");
            }
            p->joined = join;
            return tag("changed", flag(true));
        });
        ready();
        return run(callback,
                   record({{"port", natural(ip->port())},
                           {"receive", receive},
                           {"send", send},
                           {"group", text(listener->group)},
                           {"interface", natural(listener->interface_index)},
                           {"membership", membership}}),
                   site);
    }
    auto transmit = scope.verb([send_to](P, P data, Site) { return send_to(nullptr, data); });
    if (inbound)
        ready();
    return run(callback, record({{"send", transmit}, {"receive", receive}}), site);
}

namespace {
Link dial(Address ip, Monotonic::time_point due) {
    auto link = std::make_shared<Connection>(create_socket(ip.family()), ip.family() == AF_UNIX);
    auto fd = link->socket.fd;
    if (::connect(fd, ip.get(), ip.size) == 0)
        return link;
    if (!connecting() || !link->socket.poll(POLLWRNORM, due))
        return {};
    int status = 0;
    Length len = sizeof(status);
    if (!getsockopt(fd, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&status), &len) && !status)
        return link;
    return {};
}
Address local_address(const std::string& path) {
    Address address;
    auto& local = *reinterpret_cast<sockaddr_un*>(&address.raw);
    require(path.size() < sizeof(local.sun_path), "local socket path too long");
    local.sun_family = AF_UNIX;
    std::memcpy(local.sun_path, path.c_str(), path.size() + 1);
    address.size = sizeof(local);
#ifdef __APPLE__
    local.sun_len = static_cast<uint8_t>(address.size);
#endif
    return address;
}
} // namespace
Link connect_local(const std::string& path) {
    if (auto link = dial(local_address(path), Monotonic::now() + seconds(5)))
        return link;
    throw Error("unavailable");
}
std::shared_ptr<Listener> listen_local(const std::string& path) {
    auto local = local_address(path);
    auto listener = std::make_shared<Listen>(create_socket(AF_UNIX));
    auto fd = listener->socket.fd;
    if (::bind(fd, local.get(), local.size))
        throw Error("bindFailed");

    listener->binding.capture(path);
    if (::listen(fd, 16))
        throw Error("bindFailed");
    return listener;
}
Link connect(const Endpoint& peer) {
    auto due = Monotonic::now() + seconds(5);
    for (auto ip : resolve(peer.host)) {
        context.poll();
        if (Monotonic::now() >= due)
            break;
        ip.port(peer.port);
        if (auto link = dial(ip, due))
            return link;
    }
    throw Error("unavailable");
}
std::shared_ptr<Listener> listen(const Endpoint& local, int backlog) {
    auto ip = literal(local.host == "localhost" ? "127.0.0.1" : local.host);
    require(ip.has_value(), "listeners require an explicit numeric address");
    ip->port(local.port);
    auto listener = std::make_shared<Listen>(create_socket(ip->family()));
    auto fd = listener->socket.fd;

    exclusive(fd);
    if (::bind(fd, ip->get(), ip->size) || ::listen(fd, backlog))
        throw Error("bindFailed");
    listener->address = local;
    if (!local.port) {
        if (getsockname(fd, ip->get(), &ip->size))
            throw Error("bindFailed");
        listener->address.port = ip->port();
    }
    return listener;
}
} // namespace hap::rt::lib::net
namespace hap::rt::lib {
HAP_GRANT(resolver) {
    auto p = std::make_shared<net::Resolver>();
    p->name = lower_ascii(value);
    require(net::dns_name(p->name) || net::literal(p->name), "expected an authorized host");
    return resource(p);
}
HAP_STD(net,Resolve) {
    auto resolver = handle<net::Resolver>(a);
    if (lower_ascii(string(b)) != resolver->name)
        return outcome("denied");
    try {
        Cells result;
        for (auto& ip : net::resolve(resolver->name))
            result.push_back(ip.describe());
        return tag("resolved", replies(result));
    } catch (const net::Error& e) {
        return outcome(e.kind);
    }
}
} // namespace hap::rt::lib

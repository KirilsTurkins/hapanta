#ifndef _WIN32
#include <sys/un.h>
#endif
#include "standard/network/network.hpp"
#include "standard/security/grant.hpp"
#include "standard/data/providers.hpp"

namespace hap::rt::lib::net {
using namespace std::chrono;
namespace {
struct Budget {
    size_t read = 0, written = 0, limit;
    std::mutex guard;
    explicit Budget(size_t bytes) : limit(bytes) {}
};
struct Network final : Opaque {
    Endpoint endpoint;
    enum class Protocol {
        tcp,
        local,
        udp,
        udp_listener,
        tftp,
        passive,
        relay,
        quic,
        echo
    } protocol = Protocol::tcp;
    size_t first = 0, last = 0;
    bool upgrade = false;
    std::string alpn;
    PeerVerifier verify;
    DatagramOptions udp;
    bool listen = false, syslog = false, dynamic_port = false;
    size_t limit = 0, timeout = 0;
    Security tls;
};
V grant(std::string value, bool secure) {
    auto options = settings(value);
    auto p = std::make_shared<Network>();
    p->listen = value.starts_with("listen:");
    if (!secure && (value.starts_with("unix-listen:") || value.starts_with("unix-connect:"))) {
        p->protocol = Network::Protocol::local;
        p->listen = value.starts_with("unix-listen:");
        auto path = value.substr(value.find(':') + 1);
#ifdef _WIN32
        std::replace(path.begin(), path.end(), '/', '\\');
        require(path.size() > 3 && path.size() < 108 && path.substr(1, 2) == ":\\" &&
                    path.find_first_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ") == 0 &&
                    path.find(':', 2) == path.npos && path.find('\0') == path.npos,
                "expected an absolute local socket path of at most 107 bytes");
        for (size_t i = 3; i <= path.size();) {
            auto end = path.find('\\', i);
            auto piece = path.substr(i, end - i);
            require(!piece.empty() && piece.back() != '.' && piece.back() != ' ',
                    "invalid local socket path component");
            if (end == path.npos)
                break;
            i = end + 1;
        }
#else
        require(path.size() > 1 && path.size() < sizeof(sockaddr_un::sun_path) && path.front() == '/' &&
                    path.find('\0') == path.npos,
                "expected an absolute local socket path");
        for (size_t start = 1; start <= path.size();) {
            auto slash = path.find('/', start);
            auto piece = path.substr(start, slash - start);
            require(!piece.empty() && piece != "." && piece != "..", "invalid local socket path component");
            if (slash == path.npos)
                break;
            start = slash + 1;
        }
#endif
        p->endpoint.host = std::move(path);
    } else if (!secure && value.starts_with("echo:")) {
        p->protocol = Network::Protocol::echo;
        const auto host = value.substr(5);
        require(host.find(':') == host.npos || (host.starts_with('[') && host.ends_with(']')),
                "echo requires a single address without a port");
        p->endpoint = endpoint(host, 1);
    } else if (!secure && value.starts_with("udp-listen:")) {
        p->protocol = Network::Protocol::udp_listener;
        if (options.contains("group")) {
            p->udp.group = options.at("group");
            options.erase("group");
            require(!p->udp.group.empty(), "expected a multicast group");
            p->udp.share = bound(options, "share", 0, 0, 1) != 0;
            options.erase("share");
        }
        if (options.contains("send")) {
            p->udp.destination = endpoint(options.at("send"));
            options.erase("send");
            p->udp.broadcast = bound(options, "broadcast", 0, 0, 1) != 0;
            options.erase("broadcast");
        }
        if (!p->udp.group.empty() || p->udp.destination.port) {
            p->udp.interface_index = bound(options, "interface", 0, 1, UINT32_MAX);
            options.erase("interface");
        }
    } else if (!secure && value.starts_with("tftp:")) {
        p->protocol = Network::Protocol::tftp;
    } else if (!secure && value.starts_with("udp:")) {
        p->protocol = Network::Protocol::udp;
        p->udp.broadcast = bound(options, "broadcast", 0, 0, 1) != 0;
        options.erase("broadcast");
        p->udp.interface_index = bound(options, "interface", 0, 1, UINT32_MAX);
        options.erase("interface");
#ifdef _WIN32
    } else if (!secure && value.starts_with("quic:")) {
        p->protocol = Network::Protocol::quic;
        p->alpn = options["alpn"];
        require(!p->alpn.empty() && p->alpn.size() <= 255, "QUIC requires alpn of 1 to 255 bytes");
        options.erase("alpn");
#endif
    } else
        require(p->listen || value.starts_with("connect:"), "expected listen:host:port or connect:host:port");
    if (p->protocol == Network::Protocol::udp || p->udp.destination.port) {
        p->udp.hops = bound(options, "hops", 0, 1, 255);
        options.erase("hops");
    }
    // A client may discover a loopback port after launch. This separate,
    // explicit grant never widens an existing fixed endpoint or resolves DNS.
    if (!secure && (value == "connect:127.0.0.1:*" || value == "connect:[::1]:*")) {
        p->dynamic_port = true;
        value.back() = '0';
    }
    if (p->protocol != Network::Protocol::echo && p->protocol != Network::Protocol::local)
        p->endpoint = endpoint(value.substr(value.find(':') + 1), 0,
                               p->dynamic_port || p->listen || p->protocol == Network::Protocol::udp_listener);
#ifdef _WIN32
    if (p->protocol == Network::Protocol::quic && options.contains("trust")) {
        p->verify = trusted_peer(p->endpoint.host, options.at("trust"));
        options.erase("trust");
    }
#endif
    p->limit = bound(options, "bytes", 1 << 20, 1, 1u << 30);
    p->timeout = bound(options, "ms", 30000, 1, 3600000);
    if (secure && !p->listen && p->protocol == Network::Protocol::tcp && !options.contains("profile")) {
        p->upgrade = bound(options, "upgrade", 0, 0, 1) != 0;
        options.erase("upgrade");
    }
    require(!p->dynamic_port || (!options.contains("passive") && !options.contains("relay")),
            "dynamic ports require a direct loopback connection");
    const bool relay = !secure && options.contains("relay");
    if (p->protocol == Network::Protocol::tcp && !p->listen && (relay || options.contains("passive"))) {
        p->protocol = relay ? Network::Protocol::relay : Network::Protocol::passive;
        const auto key = relay ? "relay" : "passive";
        auto range = options.at(key);
        auto dash = range.find('-');
        Settings limits{{"first", range.substr(0, dash)},
                        {"last", dash == range.npos ? range : range.substr(dash + 1)}};
        p->first = bound(limits, "first", 0, 1, 65535);
        p->last = bound(limits, "last", 0, p->first, 65535);
        options.erase(key);
    }
    if (secure && p->protocol == Network::Protocol::tcp && options.contains("profile")) {
        require(options.at("profile") == "syslog", "unknown secure profile");
        p->syslog = true;
        options.erase("profile");
    }
    for (auto& pair : options) {
        auto& key = pair.first;
        require(key == "bytes" || key == "ms" || (secure && key == (p->listen ? "cert" : "trust")),
                "unknown network option");
    }
    if (secure) {
        if (p->listen && options["cert"] == "development")
            require(p->endpoint.host == "localhost", "the development certificate is only for localhost");
        if (p->syslog)
            p->tls = syslog_tls(p->listen, p->endpoint.host, options[p->listen ? "cert" : "trust"]);
        else
            p->tls = p->listen ? server_tls(options["cert"]) : client_tls(p->endpoint.host, options["trust"]);
    }
    return resource(p);
}
// The provider entry fixes the protocol. Retain the runtime capability
// check, but give each entry only its own transport references.
template <Network::Protocol protocol> V exchange(const V& arg, const V& options) {
    auto service = handle<Network>(arg);
    if (service->protocol != protocol)
        return outcome("denied");
    const auto& peer = service->endpoint;
    auto body = field(options, "bytes");
    auto data = octet_view(body);
    if (data.size() > service->limit)
        return outcome("limit");
    Context local = context;
    local.deadline = std::min(context.deadline, Monotonic::now() + milliseconds(service->timeout));
    Enter enter(local);
    try {
        context.poll();
        if constexpr (protocol == Network::Protocol::echo) {
            return echo(peer, data);
        } else if constexpr (protocol == Network::Protocol::quic) {
            return quic_exchange(peer, service->alpn, data, service->limit, service->verify);
        } else {
            static_assert(protocol == Network::Protocol::udp);
            if (truth(field(options, "mdns")) &&
                (peer.port != 5353 || (peer.host != "224.0.0.251" && peer.host != "ff02::fb")))
                return outcome("denied");
            return datagram(peer, data, truth(field(options, "reply")), service->limit, service->udp);
        }
    } catch (const Error& e) {
        return outcome(e.kind);
    } catch (const Cancelled&) {
        if (context.stop.stop_requested())
            throw;
        return outcome("timeout");
    }
}
V peer_scope(const V& value, const V& callback, Site site) {
    auto port = handle<Network>(value);
    const bool inbound = port->protocol == Network::Protocol::udp_listener;
    const bool scoped = has(callback, "run");
    const bool transfer = has(callback, "transfer") && truth(field(callback, "transfer"));
    if (transfer) {
        if (!scoped || port->protocol != Network::Protocol::tftp)
            return outcome("denied");
    } else if (scoped ? !inbound
                      : (!port->udp.group.empty() || port->udp.destination.port || port->udp.broadcast ||
                         port->udp.interface_index || (!inbound && port->protocol != Network::Protocol::udp)))
        return outcome("denied");
    auto limit = port->limit, timeout = port->timeout;
    if (scoped) {
        limit = std::min(limit, count(field(callback, "bytes")));
        timeout = std::min(timeout, count(field(callback, "ms")));
    }
    Context local = context;
    local.deadline = std::min(context.deadline, Monotonic::now() + milliseconds(timeout));
    Enter enter(local);
    try {
        context.poll();
        return with_datagrams(port->endpoint, inbound, limit, scoped ? field(callback, "run") : callback,
                              site, scoped ? &port->udp : nullptr);
    } catch (const Error& e) {
        return outcome(e.kind);
    } catch (const Cancelled&) {
        if (context.stop.stop_requested())
            throw;
        return outcome("timeout");
    }
}
V exported(const V& arg, const V& options) {
    auto service = handle<Network>(arg);
    if (!service->tls || service->upgrade || service->syslog || service->listen ||
        service->protocol != Network::Protocol::tcp)
        return outcome("denied");
    Context local = context;
    local.deadline = std::min(context.deadline, Monotonic::now() + milliseconds(service->timeout));
    Enter enter(local);
    try {
        context.poll();
        return export_exchange(service->tls, connect(service->endpoint), options, service->limit);
    } catch (const Error& e) {
        return outcome(e.kind);
    } catch (const Cancelled&) {
        if (context.stop.stop_requested())
            throw;
        return outcome("timeout");
    }
}
struct Secondary {
    const char* name;
    V handle;
};
V lend(Link link, const V& callback, const std::shared_ptr<Budget>& allowance, Site site,
       const Secondary* secondary = nullptr, bool finish = true);

// Revoke a clear prelude before TLS. Both phases share the grant budget.
// A secondary socket can reach only the numeric peer and granted ports.
V negotiated_session(const Network& service, const V& options, size_t limit, Site site) {
    auto control = connect(service.endpoint);
    auto address = control->peer();
    auto budget = std::make_shared<Budget>(limit);
    if (service.upgrade) {
        auto result = lend(control, field(options, "prelude"), budget, site, nullptr, false);
        if (!has(result, "ready"))
            return result;
    }
    if (service.tls)
        control = service.tls->handshake(std::move(control));
    if (service.protocol == Network::Protocol::tcp)
        return lend(std::move(control), field(options, "run"), budget, site);
    Borrow scope;
    // The control connection is the authority for one associated UDP
    // socket. Never resolve a name supplied in the negotiation. The
    // library stops using the stream before the datagram callback.
    if (service.protocol == Network::Protocol::relay) {
        auto opened = std::make_shared<std::atomic<bool>>(false);
        auto start = scope.verb([address, first = service.first, last = service.last, control, budget,
                                 opened](P, P plan, Site where) {
            require(plan, "expected a datagram callback");
            auto port = count(field(*plan, "port"));
            if (port < first || port > last || opened->exchange(true))
                return outcome("denied");
            if (!control->connected())
                return outcome("closed");
            auto remaining = budget->limit - std::max(budget->read, budget->written);
            return with_datagrams({address, static_cast<uint16_t>(port)}, false, remaining,
                                  field(*plan, "run"), where, nullptr, control);
        });
        Secondary relay{"relay", record({{"open", start}, {"host", text(address)}})};
        return lend(std::move(control), field(options, "run"), budget, site, &relay);
    }
    auto open = scope.verb([address, first = service.first, last = service.last, tls = service.tls,
                            budget](P, P plan, Site where) {
        require(plan, "expected a passive transfer callback");
        auto port = count(field(*plan, "port"));
        if (port < first || port > last)
            return outcome("denied");
        auto data = connect({address, static_cast<uint16_t>(port)});
        auto result = run(field(*plan, "prepare"), record({}), where);
        if (!has(result, "ready"))
            return result;
        if (tls)
            data = tls->handshake(std::move(data));
        return lend(std::move(data), field(*plan, "run"), budget, where);
    });
    Secondary passive{"passive", open};
    return lend(std::move(control), field(options, "run"), budget, site, &passive);
}
V borrow(const V& arg, const V& options, Site site) {
    auto service = handle<Network>(arg);
    const bool unix_domain = has(options, "unix") && truth(field(options, "unix"));
    const bool passive = has(options, "passive") && truth(field(options, "passive"));
    const bool relay = has(options, "relay") && truth(field(options, "relay"));
    const auto protocol = relay         ? Network::Protocol::relay
                          : passive     ? Network::Protocol::passive
                          : unix_domain ? Network::Protocol::local
                                        : Network::Protocol::tcp;
    if (service->upgrade != has(options, "prelude"))
        return outcome("denied");
    if (service->protocol != protocol || service->listen != truth(field(options, "listen")) ||
        bool(service->tls) != truth(field(options, "secure")))
        return outcome("denied");
    if (service->syslog && (!has(options, "syslog") || !truth(field(options, "syslog"))))
        return outcome("denied");
    auto fn = field(options, "run");
    auto limit = std::min(service->limit, count(field(options, "bytes")));
    auto timeout = std::min(service->timeout, count(field(options, "ms")));
    Context local = context;
    local.deadline = std::min(context.deadline, Monotonic::now() + milliseconds(timeout));
    Enter enter(local);
    std::string alpn;
    if (has(options, "alpn")) {
        if (!service->tls || service->listen || passive || service->upgrade || service->syslog)
            return outcome("denied");
        alpn = octets(field(options, "alpn"));
        require(!alpn.empty() && alpn.size() <= 255, "invalid ALPN identifier");
    }
    auto use = [limit, tls = service->tls, alpn](Link link, const V& callback, Site where) {
        if (tls)
            link = tls->handshake(std::move(link), alpn);
        return with_streams(std::move(link), callback, limit, where);
    };
    try {
        context.poll();
        if (passive || relay || service->upgrade)
            return negotiated_session(*service, options, limit, site);
        if (service->dynamic_port || has(options, "port")) {
            if (!service->dynamic_port || !has(options, "port"))
                return outcome("denied");
            const auto port = count(field(options, "port"));
            if (!port || port > 65535)
                return outcome("range");
            auto peer = service->endpoint;
            peer.port = static_cast<uint16_t>(port);
            return use(connect(peer), fn, site);
        }
        if (!service->listen)
            return use(unix_domain ? connect_local(service->endpoint.host) : connect(service->endpoint), fn,
                       site);
        auto listener = unix_domain ? listen_local(service->endpoint.host) : listen(service->endpoint, 16);
        Borrow scope;
        auto accept = scope.verb([weak = std::weak_ptr(listener), use](P, P run, Site where) {
            auto live = weak.lock();
            require(live && run, "closed listener");
            try {
                while (!stopping()) {
                    auto link = live->accept(milliseconds(50));
                    if (link)
                        return use(std::move(link), *run, where);
                }
                return outcome("stopped");
            } catch (const Error& e) {
                return outcome(e.kind);
            }
        });
        auto view = record({{"port", integer(listener->address.port)}, {"accept", accept}});
        ready();
        return run(fn, view, site);
    } catch (const Error& e) {
        return outcome(e.kind);
    } catch (const Cancelled&) {
        if (context.stop.stop_requested())
            throw;
        return outcome("timeout");
    }
}
V lend(Link link, const V& callback, const std::shared_ptr<Budget>& allowance, Site site,
       const Secondary* secondary, bool finish) {
    Borrow scope;
    auto weak = std::weak_ptr(link);
    auto input = source(scope, [allowance, weak](Site) -> SourceEvent {
        auto live = weak.lock();
        require(bool(live), "connection closed");
        try {
            auto remaining = allowance->limit - allowance->read;
            auto chunk = live->read(std::min<size_t>(remaining + 1, 8192));
            if (chunk.empty())
                return outcome("end");
            if (chunk.size() > remaining)
                return read_error(allowance->read, "limit");
            allowance->read += chunk.size();
            return chunk;
        } catch (const Error& e) {
            return read_error(allowance->read, e.kind);
        }
    });
    auto output = sink(
        scope,
        [allowance, weak](std::string_view data, Site) -> WriteReply {
            auto live = weak.lock();
            require(bool(live), "connection closed");
            std::lock_guard lock(allowance->guard);
            if (data.size() > allowance->limit - allowance->written)
                return write_error(0, "limit");
            try {
                live->write(data);
                allowance->written += data.size();
                return data.size();
            } catch (const Error& e) {
                return tag("uncertain", natural(std::min(data.size(), e.accepted)));
            }
        },
        [](Site) { return outcome("flushed"); });
    auto view = secondary
                    ? record({{"source", input}, {"sink", output}, {secondary->name, secondary->handle}})
                    : record({{"source", input}, {"sink", output}});
    auto reply = run(callback, view, site);
    scope.life->live = false;
    if (!finish)
        return reply;
    try {
        link->finish();
    } catch (const Error&) {
        return tag("cleanupFailed", reply);
    }
    return reply;
}
} // namespace
V with_streams(Link link, const V& callback, size_t limit, Site site) {
    return lend(std::move(link), callback, std::make_shared<Budget>(limit), site);
}
} // namespace hap::rt::lib::net
namespace hap::rt::lib {
HAP_GRANT(network) {
    return net::grant(value, false);
}
HAP_GRANT(secure) {
    return net::grant(value, true);
}
HAP_STD(transport,Peer) {
    return net::peer_scope(a, b, site);
}
HAP_STD(transport,Datagram) {
    return net::exchange<net::Network::Protocol::udp>(a, b);
}
HAP_STD(transport,Echo) {
    return net::exchange<net::Network::Protocol::echo>(a, b);
}
#ifdef _WIN32
HAP_STD(transport,Quic) {
    return net::exchange<net::Network::Protocol::quic>(a, b);
}
#endif
HAP_STD(transport,ExportExchange) {
    return net::exported(a, b);
}
HAP_STD(transport,Borrow) {
    return net::borrow(a, b, site);
}
} // namespace hap::rt::lib

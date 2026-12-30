#pragma once
#include "standard/application/lifecycle.hpp"
#include "standard/system/streams.hpp"

#include <map>
#include <span>

namespace hap::rt::lib::net {
struct Error final : std::exception {
    std::string kind;
    size_t accepted;
    explicit Error(std::string code = "unavailable", size_t n = 0) : kind(std::move(code)), accepted(n) {}
    const char* what() const noexcept override {
        return kind.c_str();
    }
};
struct Endpoint {
    std::string host;
    uint16_t port = 0;
    std::string authority() const;
    bool local() const;
};
using Settings = std::map<std::string, std::string, std::less<>>;
Settings settings(std::string& base);
size_t bound(const Settings& data, std::string_view key, size_t fallback, size_t minimum, size_t maximum);
Endpoint endpoint(std::string_view text, uint16_t default_port = 0, bool dynamic = false);
struct Channel {
    virtual std::string read(size_t limit) = 0;
    virtual void write(std::string_view data) = 0;
    virtual void finish() = 0;
    virtual std::string peer() {
        return {};
    }
    virtual bool connected() = 0;
    virtual ~Channel() = default;
};
using Link = std::shared_ptr<Channel>;
struct Listener {
    Endpoint address;
    virtual Link accept(std::chrono::milliseconds wait) = 0;
    virtual ~Listener() = default;
};
struct Credentials {
    virtual Link handshake(Link raw, std::string_view alpn = {}) = 0;
    virtual std::string certificate() const = 0;
    virtual ~Credentials() = default;
};
using Security = std::shared_ptr<Credentials>;
Link connect(const Endpoint& peer);
V echo(const Endpoint& peer, std::string_view data);
Link connect_local(const std::string& path);
std::shared_ptr<Listener> listen_local(const std::string& path);
struct DatagramOptions {
    std::string group;
    Endpoint destination;
    size_t interface_index = 0, hops = 0;
    bool broadcast = false, share = false;
};
V with_datagrams(const Endpoint& endpoint, bool inbound, size_t limit, const V& run, Site site,
                 const DatagramOptions* scoped, Link control = {});
V datagram(const Endpoint& peer, std::string_view data, bool reply, size_t limit, const DatagramOptions& options);
// When supplied, verify a borrowed Schannel certificate against the grant's exclusive DER root.
using PeerVerifier = std::function<void(const void*)>;
PeerVerifier trusted_peer(const std::string& dns, const std::string& root);
V quic_exchange(const Endpoint& peer, const std::string& alpn, std::string_view data, size_t limit,
                const PeerVerifier& verify);
std::shared_ptr<Listener> listen(const Endpoint& local, int backlog);
Security client_tls(const std::string& dns, const std::string& trust = {});
V export_exchange(const Security& security, Link link, const V& options, size_t limit);
Security project_tls(const std::string& certificate);
Security server_tls(const std::string& thumbprint);
Security syslog_tls(bool listen, const std::string& dns, const std::string& config);
V with_streams(Link link, const V& callback, size_t limit, Site site);
} // namespace hap::rt::lib::net

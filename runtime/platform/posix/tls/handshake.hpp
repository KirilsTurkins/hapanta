#pragma once
#include "platform/posix/tls/certificate.hpp"
#include "platform/posix/tls/keys.hpp"

namespace hap::rt::lib::net::tls {
inline constexpr unsigned aes128 = 0x1301, chacha = 0x1303, p256 = 23;
inline constexpr size_t hello_limit = 128u << 10, flight_limit = 4u << 20;

struct Parameters {
    std::string local, remote;
};

// TLS handshake messages include their type and three-byte length. The
// transport owns record boundaries, encryption levels and packet counters.
struct Flight {
    virtual ~Flight() = default;
    virtual void send(View frame) = 0;
    virtual std::string receive() = 0;
    virtual void install(bool outgoing, bool application, unsigned suite, const Key& secret) = 0;
    virtual void boundary() = 0;
};
Key client(Flight& io, const Trust& trust, View protocol, Parameters* quic = nullptr);
Key server(Flight& io, const Identity& identity, View protocol);

struct ClientOffer {
    std::string session, point, stable;
    unsigned suite = 0;
    bool sni = false;
};
ClientOffer parse_client(View hello, View protocol, bool retry);
std::string server_hello(const ClientOffer& offer, View point);
std::string client_hello(View host, View session, View point, View protocol, const Parameters* quic);
unsigned parse_server(View hello, View session, View& point);
bool encrypted_extensions(View body, View protocol, bool sni, Parameters* quic);
std::string negotiated(View protocol, bool sni);
} // namespace hap::rt::lib::net::tls

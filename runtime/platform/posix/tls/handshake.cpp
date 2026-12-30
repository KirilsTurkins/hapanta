#include "platform/posix/tls/handshake.hpp"
#include "standard/network/address.hpp"
#include <set>

namespace hap::rt::lib::net::tls {
namespace {
View body(View message, unsigned expected) {
    Cursor frame{message};
    check(frame.get() == expected);
    return vector_body(frame.data, 3);
}

struct Transcript {
    Flight& io;
    Hash hash{};
    void retry() {
        auto synthetic = message(254, view(snapshot(hash)));
        hash = Hash{};
        hash.update(raw(synthetic));
    }
    void send(View frame) {
        io.send(frame);
        hash.update(raw(frame));
    }
    std::string receive(unsigned type) {
        auto frame = io.receive();
        auto data = body(frame, type);
        hash.update(raw(frame));
        return std::string(data);
    }
    std::string signed_message() const {
        return std::string(64, ' ') + "TLS 1.3, server CertificateVerify" + byte(0) +
               std::string(view(snapshot(hash)));
    }
    void finish(const Key& secret) {
        send(message(20, view(finished(secret, hash).data)));
    }
    void verify(const Key& secret) {
        auto expected = finished(secret, hash);
        auto data = receive(20);
        check(fixed_equal(data, view(expected.data)), "tlsFailed");
        io.boundary();
    }
};

Chain certificates(View encoded) {
    Cursor body{encoded};
    check(body.vector(1).empty());
    Cursor list{body.vector(3)};
    body.end();
    Chain path;
    while (!list.empty()) {
        auto der = list.vector(3);
        check(!der.empty() && der.size() <= (1u << 20) && path.size() < 16, "certificateRejected");
        path.emplace_back(der);
        // No per-certificate extensions have been requested.
        check(list.vector().empty());
    }
    return path;
}
std::string encode(const Chain& path) {
    std::string list;
    for (const auto& item : path)
        list += vector_of(item, 3) + u16(0);
    check(list.size() + 4 <= flight_limit, "tlsLimit");
    return message(11, byte(0) + vector_of(list, 3));
}

void requested(View encoded) {
    // The client has no implicit OS identity. If the peer requests
    // authentication we answer with an empty Certificate message.
    Cursor body{encoded};
    check(body.vector(1).empty());
    Cursor list{body.vector()};
    body.end();
    std::set<unsigned> seen;
    while (!list.empty()) {
        auto type = list.read();
        auto contents = list.vector();
        check(seen.size() < 256 && seen.insert(type).second);
        if (type == 13) {
            auto values = vector_body(contents);
            check(!values.empty() && values.size() % 2 == 0);
        }
    }
    check(seen.contains(13));
}

void key_exchange(Flight& io, Schedule& schedule, const Hash& transcript, const asymmetric::P256Key& key,
                  View share, unsigned suite, bool accepting) {
    Key shared;
    check(key.agree(raw(share), shared.data));
    schedule.handshake(shared, transcript);
    io.install(accepting, false, suite, schedule.server);
    io.install(!accepting, false, suite, schedule.client);
}
} // namespace

Key client(Flight& io, const Trust& trust, View protocol, Parameters* quic) {
    Transcript state{io};
    Schedule keys;
    asymmetric::P256Key key;
    std::array<uint8_t, 65> public_key{};
    check(key.generate(public_key), "tlsCredentials");
    auto session = quic ? std::string() : random_string(32);
    state.send(client_hello(trust.host, session, view(public_key), protocol, quic));
    auto hello = state.receive(2);
    View point;
    auto suite = parse_server(hello, session, point);
    key_exchange(io, keys, state.hash, key, point, suite, false);
    bool matched = encrypted_extensions(state.receive(8), protocol,
                                        !ip::ipv4(trust.host) && !ip::ipv6(trust.host), quic);

    auto frame = io.receive();
    bool request = !frame.empty() && frame.front() == 13;
    if (request) {
        requested(body(frame, 13));
        state.hash.update(raw(frame));
        frame = io.receive();
    }
    auto peer = trust.verify(certificates(body(frame, 11)));
    state.hash.update(raw(frame));
    auto data = state.signed_message();
    auto proof = state.receive(15);
    Cursor signature{proof};
    auto algorithm = signature.read();
    auto bytes = signature.vector();
    signature.end();
    check(peer.signature(algorithm, data, bytes), "certificateRejected");
    state.verify(keys.server);

    auto client_handshake = keys.client;
    auto exporter = keys.application(state.hash);
    io.install(false, true, suite, keys.server);
    if (request)
        state.send(encode({}));
    state.finish(client_handshake);
    io.install(true, true, suite, keys.client);
    // A server can complete TLS without selecting an application protocol.
    // Return the protocol-specific error before the stream is borrowed.
    check(matched, "tlsProtocol");
    return exporter;
}

Key server(Flight& io, const Identity& identity, View protocol) {
    Transcript state{io};
    Schedule keys;
    auto offer = parse_client(state.receive(1), protocol, false);
    io.boundary();
    if (offer.point.empty()) {
        // A client may initially supply only an X25519 share while
        // advertising P-256. Retry once, preserving the original transcript.
        state.retry();
        state.send(server_hello(offer, {}));
        auto second = parse_client(state.receive(1), protocol, true);
        io.boundary();
        check(offer.stable == second.stable && offer.suite == second.suite);
        offer = std::move(second);
    }
    asymmetric::P256Key key;
    std::array<uint8_t, 65> public_key{};
    check(key.generate(public_key), "tlsCredentials");
    state.send(server_hello(offer, view(public_key)));
    auto suite = offer.suite;
    key_exchange(io, keys, state.hash, key, offer.point, suite, true);
    state.send(negotiated(protocol, offer.sni));
    state.send(encode(identity.chain));
    auto signature = identity.sign(state.signed_message());
    state.send(message(15, u16(0x0403) + vector_of(signature)));
    state.finish(keys.server);
    auto client_handshake = keys.client;
    auto exporter = keys.application(state.hash);
    io.install(true, true, suite, keys.server);
    state.verify(client_handshake);
    io.install(false, true, suite, keys.client);
    return exporter;
}
} // namespace hap::rt::lib::net::tls

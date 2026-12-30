#include "platform/posix/tls/session.hpp"
#include "standard/security/cipher.hpp"

namespace hap::rt::lib::net::tls {
namespace {
constexpr size_t record_size = 1u << 14, overhead = 256;
std::string prefix(unsigned type, size_t size) {
    return byte(type) + u16(0x0303) + u16(size);
}
} // namespace

void Traffic::set(unsigned suite, const Key& next) {
    check(suite == aes128 || suite == chacha);
    width = suite == aes128 ? 16 : 32;
    secret = next;
    key = expand(secret, "key", {}, width);
    iv = expand(secret, "iv", {}, 12);
    counter = 0;
}
void Traffic::update() {
    set(width == 16 ? aes128 : chacha, expand(secret, "traffic upd"));
}

Sensitive<12> Traffic::nonce() {
    // Conservatively bound both suites below the AES-GCM limit in
    // RFC 8446 section 5.5. Never reuse a sequence number after failure.
    check(width && counter < (uint64_t{1} << 24), "tlsLimit");
    Sensitive<12> nonce;
    std::copy_n(iv.data.begin(), 12, nonce.data.begin());
    auto value = counter++;
    for (size_t i = 12; i > 4; --i) {
        nonce.data[i - 1] ^= static_cast<uint8_t>(value);
        value >>= 8;
    }
    return nonce;
}

std::string Traffic::seal(unsigned type, View body) {
    check(body.size() <= record_size, "tlsLimit");
    std::string plain(body);
    plain += static_cast<char>(type);
    auto header = prefix(23, plain.size() + 16);
    std::string sealed(plain.size() + 16, 0);
    auto out = destination(sealed);
    auto ok = crypto::authenticated(width == 16, Input(key.data).first(width), nonce().data, raw(header),
                                    raw(plain), out.first(plain.size()), {}, out.last(16));
    digest_impl::erase(plain.data(), plain.size());
    check(ok, "tlsFailed");
    return header + sealed;
}
std::string Traffic::open(View header, View sealed, unsigned& type) {
    check(sealed.size() >= 17 && sealed.size() <= record_size + overhead);
    std::string body(sealed.size() - 16, 0);
    auto bytes = raw(sealed);
    check(crypto::authenticated(width == 16, Input(key.data).first(width), nonce().data, raw(header),
                                bytes.first(body.size()), destination(body), bytes.last(16), {}),
          "tlsFailed");
    auto at = body.find_last_not_of('\0');
    check(at != std::string::npos && at <= record_size);
    type = static_cast<uint8_t>(body[at]);
    check(type == 21 || type == 22 || type == 23);
    body.resize(at);
    return body;
}

void Session::fill(size_t n) {
    while (pending.size() - offset < n) {
        pending.erase(0, offset);
        offset = 0;
        auto chunk = transport->read(record_size + overhead + 5);
        check(!chunk.empty(), "tlsTruncated");
        pending += chunk;
    }
}

Packet Session::packet() {
    for (;;) {
        fill(5);
        Cursor parser{View(pending).substr(offset, 5)};
        unsigned type = parser.get(), version = parser.read(), length = parser.read();
        check(length > 0 && length <= record_size + (type == 23 ? overhead : 0), "tlsLimit");
        // A server refusing our ClientHello can send its alert before
        // choosing a version. This exception only reports the rejection.
        const bool initial_alert = !accepting && !incoming.width && type == 21 && length == 2;
        const bool initial_hello = accepting && !compat && type == 22;
        check(version == 0x0303 || (version == 0x0301 && (initial_hello || initial_alert)));
        fill(length + 5);
        auto header = View(pending).substr(offset, 5);
        auto data = View(pending).substr(offset + 5, length);
        offset += length + 5;
        if (type == 20) {
            // Compatibility records may only appear from ClientHello to
            // peer Finished. They never enter the handshake transcript.
            check(compat && !ready && data == "\x01" && ++clear_count <= 4);
            continue;
        }
        if (!incoming.width) {
            check(type == 22 || type == 21);
            return {type, std::string(data)};
        }
        check(type == 23);
        auto body = incoming.open(header, data, type);
        return {type, std::move(body)};
    }
}
void Session::transmit(unsigned type, View data) {
    while (!data.empty()) {
        auto body = data.substr(0, record_size);
        if (outgoing.width)
            transport->write(outgoing.seal(type, body));
        else
            transport->write(prefix(type, body.size()).append(body));
        data.remove_prefix(body.size());
    }
}

void Session::send(View frame) {
    transmit(22, frame);
    compat = true;
}
void Session::boundary() {
    // No bytes of the next message can share the previous key epoch.
    check(handshakes.empty());
}
void Session::install(bool sending, bool application, unsigned suite, const Key& secret) {
    if (!sending)
        boundary();
    auto& traffic = sending ? outgoing : incoming;
    check(application == bool(traffic.width));
    traffic.set(suite, secret);
}

std::string Session::frame() {
    if (handshakes.size() < 4)
        return {};
    Cursor header{View(handshakes).substr(0, 4)};
    auto type = header.get();
    size_t n = header.read(3);
    check(n <= (type == 11 ? flight_limit : hello_limit), "tlsLimit");
    if (handshakes.size() < n + 4)
        return {};
    auto bytes = handshakes.substr(0, n + 4);
    handshakes.erase(0, n + 4);
    return bytes;
}
std::string Session::receive() {
    while (true) {
        if (auto bytes = frame(); !bytes.empty()) {
            compat = true;
            return bytes;
        }
        auto record = packet();
        if (record.type == 21)
            throw Error(accepting ? "tlsFailed" : "peerRejected");
        check(record.type == 22 && !record.bytes.empty());
        handshakes += record.bytes;
    }
}
} // namespace hap::rt::lib::net::tls

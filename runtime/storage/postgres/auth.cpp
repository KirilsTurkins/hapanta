#include "storage/postgres/wire.hpp"
#include "standard/security/security.hpp"
#include "standard/security/crypto.hpp"
#include <array>
#include "text/base64.hpp"
namespace hap::rt::lib::db::pg {
namespace {
constexpr char mechanism[] = "SCRAM-SHA-256";
constexpr auto failed = "authenticationFailed";
struct Key {
    uint8_t bytes[32]{};
    Key() = default;
    Key(const Key&) = delete;
    ~Key() {
        crypto::erase(bytes, sizeof(bytes));
    }
    View view() const {
        return {reinterpret_cast<const char*>(bytes), sizeof(bytes)};
    }
    void hash(View data, Key* secret = nullptr) {
#ifdef _WIN32
        auto alg = secret ? BCRYPT_HMAC_SHA256_ALG_HANDLE : BCRYPT_SHA256_ALG_HANDLE;
        expect(BCryptHash(alg, secret ? secret->bytes : nullptr, secret ? 32 : 0,
                          reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())),
                          static_cast<ULONG>(data.size()), bytes, 32) >= 0,
               failed);
#else
        using Sha = digest_impl::Sha2<256>;
        auto input = digest_impl::Input(reinterpret_cast<const uint8_t*>(data.data()), data.size());
        if (secret)
            digest_impl::mac<Sha>(secret->bytes, input, bytes);
        else
            digest_impl::digest<Sha>(input, bytes);
#endif
    }
};
std::string decoded(View value) {
    expect(!value.empty() && value.size() <= 2048, failed);
    auto bytes = encoding::unbase64(value);
    expect(bytes.has_value(), failed);
    return std::move(*bytes);
}
std::string challenge(Wire& wire, uint32_t code) {
    auto frame = wire.receive(8192);
    expect(frame.type == 'R', failed);
    Fields input{frame.body};
    expect(input.u32() == code, failed);
    return std::string(input.data);
}
void reply(Wire& wire, View bytes) {
    Packet packet;
    packet.message('p', bytes);
    wire.send(packet);
}
// PostgreSQL SASL exchange. Never put the service credential on the wire or in a fault.
void scram(Wire& wire, const Profile& profile) {
    auto methods = challenge(wire, 10);
    Fields offered{methods};
    bool supported = false;
    for (;;) {
        auto method = offered.text();
        if (method.empty())
            break;
        if (method == mechanism)
            supported = true;
    }
    offered.end();
    expect(supported, failed);
    auto nonce = random_hex(24);
    auto first = "n=,r=" + nonce;
    Packet start;
    start.text(mechanism);
    start.sized("n,," + first);
    reply(wire, start.data);
    auto response = challenge(wire, 11);
    auto salt_at = response.find(",s=");
    auto count_at = response.find(",i=");
    expect(response.starts_with("r=" + nonce) && salt_at != response.npos && count_at != response.npos &&
               salt_at > nonce.size() + 2 && count_at > salt_at + 3 && response.find(',') == salt_at,
           failed);
    auto combined = response.substr(2, salt_at - 2);
    for (auto c : combined)
        expect(c >= '!' && c <= '~' && c != ',', failed);
    auto salt = decoded(View(response).substr(salt_at + 3, count_at - salt_at - 3));
    auto rounds = View(response).substr(count_at + 3);
    uint32_t count{};
    auto end = rounds.data() + rounds.size();
    auto status = std::from_chars(rounds.data(), end, count);
    expect(status.ec == std::errc{} && status.ptr == end && count >= 4096 && count <= 1000000, failed);
    auto secret = profile.password();
    Key salted, client, stored, signature, server, expected;
#ifdef _WIN32
    expect(BCryptDeriveKeyPBKDF2(BCRYPT_HMAC_SHA256_ALG_HANDLE, secret->data.data(),
                                 static_cast<ULONG>(secret->data.size()),
                                 reinterpret_cast<PUCHAR>(salt.data()), static_cast<ULONG>(salt.size()),
                                 count, salted.bytes, 32, 0) >= 0,
           failed);
#else
    // SCRAM-SHA-256 (RFC 7677) needs exactly one PBKDF2 block.
    using Sha = digest_impl::Sha2<256>;
    Key u;
    salt.append("\0\0\0\1", 4);
    digest_impl::mac<Sha>(secret->data, {reinterpret_cast<const uint8_t*>(salt.data()), salt.size()},
                          u.bytes);
    std::copy_n(u.bytes, 32, salted.bytes);
    for (uint32_t r = 1; r < count; ++r) {
        if (!(r % 256))
            context.poll();
        digest_impl::mac<Sha>(secret->data, u.bytes, u.bytes);
        for (size_t j = 0; j < 32; ++j)
            salted.bytes[j] ^= u.bytes[j];
    }
#endif
    secret->clear();
    std::string final = "c=biws,r=" + combined;
    auto transcript = first + "," + response + "," + final;
    client.hash("Client Key", &salted);
    stored.hash(client.view());
    signature.hash(transcript, &stored);
    server.hash("Server Key", &salted);
    expected.hash(transcript, &server);
    for (size_t i = 0; i < 32; ++i)
        client.bytes[i] ^= signature.bytes[i];
    reply(wire, final + ",p=" + encoding::base64(client.view()));
    auto last = challenge(wire, 12);
    expect(last.starts_with("v="), failed);
    auto verifier = decoded(View(last).substr(2));
    expect(fixed_equal(verifier, expected.view()), failed);
    expect(challenge(wire, 0).empty(), failed);
}
} // namespace
void authenticate(Wire& wire, const Profile& profile) {
    wire.link = net::connect(profile.host);
    if (!profile.local) {
        Packet ssl;
        ssl.u32(8);
        ssl.u32(80877103);
        wire.send(ssl);
        // Consume exactly the single negotiation byte before TLS.
        expect(wire.link->read(1) == "S", "tlsRequired");
        auto tls = net::client_tls(profile.host.host, profile.trust);
        wire.link = tls->handshake(std::move(wire.link));
    }
    Packet settings, request;
    settings.u32(3u << 16);
    settings.text("user");
    settings.text(profile.user);
    settings.text("database");
    settings.text(profile.database);
    settings.text("client_encoding");
    settings.text("UTF8");
    settings.text("application_name");
    settings.text("Hapanta");
    settings.text("options");
    settings.text("-c statement_timeout=30000 -c lock_timeout=2000 -c standard_conforming_strings=on");
    settings.byte(0);
    request.message(0, settings.data);
    wire.send(request);
    scram(wire, profile);
    auto ready = wire.receive(8192);
    expect(ready.type == 'Z' && ready.body == "I", failed);
}
} // namespace hap::rt::lib::db::pg

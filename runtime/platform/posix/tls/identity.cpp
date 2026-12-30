#include "platform/posix/tls/certificate.hpp"
#include "platform/posix/legacy_checksum.hpp"
#include "text/base64.hpp"
#include <chrono>

namespace hap::rt::lib::net::tls {
using namespace std::string_view_literals;
namespace {
using der::Reader;
using der::validate;

// Key material stays in the scope of the grant. It is not part of the
// application image and is never copied into a development announcement.
struct Wipe {
    std::string& data;
    ~Wipe() {
        digest_impl::erase(data.data(), data.size());
    }
};

template <class Emit> void blocks(View pem, Emit emit) {
    constexpr View begin = "-----BEGIN ", whitespace = " \r\n\t";
    while (true) {
        size_t start = pem.find_first_not_of(whitespace);
        if (start == View::npos)
            return;
        pem.remove_prefix(start);
        validate(pem.starts_with(begin));
        pem.remove_prefix(begin.size());
        auto n = pem.find("-----");
        validate(n > 0 && n <= 64);
        auto type = pem.substr(0, n);
        validate(type.find_first_not_of(" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") == View::npos);
        pem.remove_prefix(n + 5);
        auto end = "-----END " + std::string(type) + "-----";
        auto at = pem.find(end);
        validate(at != View::npos && at > 0 && at <= (2u << 20));
        auto body = pem.substr(0, at);
        validate((body.starts_with("\n") || body.starts_with("\r\n")) && body.back() == '\n');
        std::string buffer;
        buffer.reserve(at);
        Wipe clear{buffer};
        for (char c : body)
            if (whitespace.find(c) == View::npos)
                buffer.push_back(c);
        auto data = encoding::unbase64(buffer);
        validate(data.has_value());
        Wipe wipe{*data};
        validate(!data->empty() && data->size() <= (1u << 20));
        emit(type, View(*data));
        pem.remove_prefix(at + end.size());
        validate(pem.empty() || whitespace.find(pem.front()) != View::npos);
    }
}

std::string time_value(std::chrono::sys_seconds time) {
    using namespace std::chrono;
    auto date = floor<days>(time);
    year_month_day calendar{date};
    hh_mm_ss clock{time - date};
    int year = int(calendar.year());
    validate(year >= 1950 && year <= 9999);
    auto pair = [](int value) { return std::to_string(value + 100).substr(1); };
    auto data = year < 2050 ? pair(year % 100) : std::to_string(year);
    data += pair(unsigned(calendar.month())) + pair(unsigned(calendar.day()));
    data += pair(int(clock.hours().count())) + pair(int(clock.minutes().count())) +
            pair(int(clock.seconds().count())) + "Z";
    return der::item(year < 2050 ? 23 : 24, data);
}

// Short-lived, self-signed loopback leaf. Never an issuer, never installed
// in any trust store. project_tls pins its exact encoding out of band.
std::string development(const Identity& owner, View share) {
    using namespace std::chrono;
    using namespace der;
    auto now = floor<seconds>(system_clock::now());
    auto name = sequence(item(49, sequence(oid("\x55\x04\x03") + item(12, "localhost"))));
    auto validity = sequence(time_value(now - minutes(5)) + time_value(now + hours(24)));
    auto spki = sequence(sequence(oid(ec_key_oid) + oid(p256_oid)) + bits(share));
    auto algorithm = sequence(oid(sha256_ec_oid));
    auto extension = [](View identifier, View encoded, bool critical = false) {
        return sequence(oid(identifier) + (critical ? item(1, "\xff") : "") + item(4, encoded));
    };
    auto names = item(130, "localhost") + item(135, "\x7f\0\0\1"sv) + item(135, std::string(15, 0) + "\x01");
    auto extensions =
        extension("\x55\x1d\x13", sequence(""), true) + extension("\x55\x1d\x0f", item(3, "\x07\x80"), true) +
        extension("\x55\x1d\x25", sequence(oid(server_use))) + extension("\x55\x1d\x11", sequence(names));
    auto serial = random_string(16);
    serial[0] = char((static_cast<uint8_t>(serial[0]) & 0x7f) | 0x40);
    auto body = sequence(item(160, positive("\x02")) + positive(serial) + algorithm + name + validity + name +
                         spki + item(163, sequence(extensions)));
    return sequence(body + algorithm + bits(owner.sign(body)));
}

void import_key(View type, View encoded, asymmetric::P256Key& key, std::span<uint8_t> share) {
    const bool wrapped = type == "PRIVATE KEY";
    if (wrapped) {
        Reader key_info{der::only(48, encoded)};
        validate(key_info.expect(2) == "\0"sv);
        auto algorithm = key_info.sequence();
        validate(algorithm.expect(6) == ec_key_oid && algorithm.expect(6) == p256_oid);
        algorithm.end();
        encoded = key_info.expect(4);
        key_info.end();
    } else
        validate(type == "EC PRIVATE KEY");
    Reader fields{der::only(48, encoded)};
    validate(fields.expect(2) == "\x01");
    auto secret = fields.expect(4);
    validate(secret.size() == 32);
    if (fields.has(160))
        validate(der::only(6, fields.expect(160)) == p256_oid);
    else
        validate(wrapped);
    validate(key.load(raw(secret), share));
    if (fields.has(161)) {
        Reader public_key{fields.expect(161)};
        validate(public_key.bits() == view(share));
        public_key.end();
    }
    fields.end();
}

void import_identity(Identity& identity, View pem, std::span<uint8_t> share) {
    bool loaded = false;
    blocks(pem, [&](View type, View data) {
        if (type == "CERTIFICATE") {
            validate(identity.chain.size() < 16);
            identity.chain.emplace_back(data);
        } else {
            validate(!loaded);
            import_key(type, data, identity.key, share);
            loaded = true;
        }
    });
    validate(loaded && !identity.chain.empty());
}
std::string fingerprint(View certificate) {
    // SHA-1 is used only for the existing 40-hex-digit credential selector,
    // never to authenticate a peer or sign a certificate.
    std::array<uint8_t, 20> value{};
    digest_impl::digest<digest_impl::Sha1>(raw(certificate), value.data());
    constexpr char digits[] = "0123456789abcdef";
    std::string hex;
    for (auto byte : value) {
        hex += digits[byte >> 4];
        hex += digits[byte & 15];
    }
    return hex;
}
} // namespace

Chain certificates_from_pem(View pem) {
    Chain chain;
    blocks(pem, [&](View type, View data) {
        validate(type == "CERTIFICATE" && chain.size() < 4096);
        chain.emplace_back(data);
    });
    validate(!chain.empty());
    return chain;
}

Identity::Identity(const std::string& config) {
    std::array<uint8_t, 65> share{};
    if (config == "development") {
        check(key.generate(share), "tlsCredentials");
        chain.push_back(development(*this, view(share)));
    } else if (config.starts_with("/")) {
        std::string data;
        Wipe wipe{data};
        read_credentials(config, data);
        import_identity(*this, data, share);
    } else {
        auto id = lower(config);
        check(id.size() == 40 && id.find_first_not_of("0123456789abcdef") == View::npos,
              "certificateUnavailable");
        auto data = credential("Hapanta/TLS/" + id);
        check(bool(data), "certificateUnavailable");
        import_identity(*this, view(data->data), share);
        validate(fingerprint(chain.front()) == id);
    }
    Certificate leaf{chain.front()};
    leaf.current();
    validate(!leaf.ca && (!leaf.has_usage || (leaf.usage & 0x80)));
    validate(!leaf.key.rsa && byte(4) + leaf.key.first + leaf.key.second == view(share));
    if (config == "development") {
        leaf.server("localhost");
        validate(leaf.key.signature(leaf.algorithm, leaf.tbs, leaf.signature, true));
    }
    for (size_t i = 1; i < chain.size(); ++i)
        validate(Certificate(chain[i - 1]).issued_by(Certificate(chain[i]), i - 1));
}

std::string Identity::sign(View input) const {
    std::array<uint8_t, 64> signature{};
    check(key.sign(hash(input), signature), "tlsCredentials");
    return der::signature(view(signature));
}
} // namespace hap::rt::lib::net::tls

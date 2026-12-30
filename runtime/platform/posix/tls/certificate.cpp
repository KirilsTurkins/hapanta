#include "platform/posix/tls/certificate.hpp"
#include "standard/network/address.hpp"
#include "standard/security/rsa.hpp"
#include <chrono>
#include <set>

namespace hap::rt::lib::net::tls {
using namespace std::string_view_literals;
using der::Reader;
using der::validate;
namespace {
void optional_null(Reader& alg) {
    if (!alg.data.empty())
        validate(alg.expect(5).empty());
    alg.end();
}
unsigned signature_algorithm(View bytes) {
    Reader alg{bytes};
    auto oid = alg.expect(6);
    if (oid.size() == 8 && oid.starts_with("\x2a\x86\x48\xce\x3d\x04\x03")) {
        alg.end();
        auto n = static_cast<uint8_t>(oid.back());
        validate(n >= 2 && n <= 4);
        return (n + 2) * 256 + 3;
    }
    if (oid.size() == 9 && oid.starts_with("\x2a\x86\x48\x86\xf7\x0d\x01\x01")) {
        optional_null(alg);
        auto n = static_cast<uint8_t>(oid.back());
        validate(n >= 11 && n <= 13);
        return (n - 7) * 256 + 1;
    }
    throw Error("certificateRejected");
}
int64_t timestamp(der::Item time) {
    using namespace std::chrono;
    auto s = time.body;
    validate(((time.tag == 23 && s.size() == 13) || (time.tag == 24 && s.size() == 15)) && s.back() == 'Z');
    auto pair = [&]() {
        validate(s[0] >= '0' && s[0] <= '9' && s[1] >= '0' && s[1] <= '9');
        unsigned n = 10 * (s[0] - '0') + s[1] - '0';
        s.remove_prefix(2);
        return n;
    };
    int y = static_cast<int>(pair());
    if (time.tag == 24)
        y = 100 * y + static_cast<int>(pair());
    else
        y += y >= 50 ? 1900 : 2000;
    auto m = pair(), d = pair(), h = pair(), minute = pair(), sec = pair();
    year_month_day date{year{y}, month{m}, day{d}};
    validate(date.ok() && y >= 1 && h < 24 && minute < 60 && sec < 60);
    return duration_cast<seconds>(sys_days(date).time_since_epoch()).count() + h * 3600 + minute * 60 + sec;
}
bool dns_match(View name, View host) {
    if (name == host)
        return true;
    if (!name.starts_with("*."))
        return false;
    auto dot = host.find('.');
    if (dot == 0 || dot == host.npos || name.find('.', 2) == name.npos)
        return false;
    return host.substr(dot) == name.substr(1);
}
} // namespace

PublicKey PublicKey::parse(View spki) {
    Reader fields{spki};
    auto algorithm = fields.sequence();
    auto oid = algorithm.expect(6);
    auto bits = fields.bits();
    fields.end();
    if (oid == ec_key_oid) {
        auto curve = algorithm.expect(6);
        algorithm.end();
        size_t width = curve == p256_oid                   ? 32
                       : curve == "\x2b\x81\x04\x00\x22"sv ? 48
                       : curve == "\x2b\x81\x04\x00\x23"sv ? 66
                                                           : 0;
        validate(width && bits.size() == 2 * width + 1 && bits[0] == 4);
        return {std::string(bits.substr(1, width)), std::string(bits.substr(1 + width)), false};
    }
    validate(oid == rsa_key_oid);
    optional_null(algorithm);
    Reader pk{der::only(48, bits)};
    auto n = pk.magnitude(1024), e = pk.magnitude(4);
    pk.end();
    validate(asymmetric::public_components(raw(n), raw(e), 256));
    return {std::string(n), std::string(e), true};
}

bool PublicKey::signature(unsigned algorithm, View message, View signature, bool certificate) const {
    // CertificateVerify permits RSA-PSS and ties each ECDSA curve to one
    // digest. Certificate signatures separately permit SHA-2 PKCS#1 v1.5.
    const bool pss = algorithm >= 0x0804 && algorithm <= 0x0806;
    auto digest = pss ? algorithm & 255 : algorithm >> 8;
    if (digest < 4 || digest > 6)
        return false;
    std::array<uint8_t, 64> data{};
    if (digest == 4)
        digest_impl::digest<digest_impl::Sha2<256>>(raw(message), data.data());
    else if (digest == 5)
        digest_impl::digest<digest_impl::Sha2<384>>(raw(message), data.data());
    else
        digest_impl::digest<digest_impl::Sha2<512>>(raw(message), data.data());
    auto hash = Input(data).first((digest - 2) * 16);
    if (rsa) {
        if (!pss && (!certificate || (algorithm & 255) != 1))
            return false;
        using asymmetric::RsaScheme;
        return asymmetric::rsa_verify(raw(first), raw(second), hash, raw(signature),
                                      pss ? RsaScheme::pss : RsaScheme::pkcs1);
    }
    if ((algorithm & 255) != 3 || (!certificate && first.size() != (digest == 6 ? 66 : hash.size())))
        return false;
    return asymmetric::ecdsa(raw(first), raw(second), hash, raw(der::coordinates(signature, first.size())));
}

Certificate::Certificate(View encoded) : der(encoded) {
    validate(!encoded.empty() && encoded.size() <= 1u << 20);
    Reader outer{der::only(48, encoded)};
    auto body = outer.next();
    validate(body.tag == 48);
    tbs = body.raw;
    auto alg = outer.expect(48);
    algorithm = signature_algorithm(alg);
    signature = outer.bits();
    outer.end();
    validate(!signature.empty());
    Reader fields{body.body};
    bool v3 = fields.has(160);
    if (v3)
        validate(der::only(2, fields.expect(160)) == "\x02");
    fields.magnitude(20);
    validate(fields.expect(48) == alg);
    issuer = fields.expect(48);
    validate(!issuer.empty());
    auto validity = fields.sequence();
    start = timestamp(validity.next());
    end = timestamp(validity.next());
    validity.end();
    validate(start <= end);
    subject = fields.expect(48);
    key = PublicKey::parse(fields.expect(48));
    if (!fields.data.empty()) {
        validate(v3);
        extensions(der::only(48, fields.expect(163)));
    }
    fields.end();
}

void Certificate::extensions(View body) {
    Reader entries{body};
    std::set<View> seen;
    validate(!body.empty());
    while (!entries.data.empty()) {
        auto ext = entries.sequence();
        auto oid = ext.expect(6);
        validate(!oid.empty() && oid.size() <= 128 && seen.size() < 128 && seen.insert(oid).second);
        bool critical = ext.has(1);
        if (critical)
            validate(ext.boolean());
        Reader value{ext.expect(4)};
        ext.end();
        if (oid == "\x55\x1d\x13") { // basic constraints
            auto fields = value.sequence();
            if (fields.has(1)) {
                ca = fields.boolean();
                validate(ca);
            }
            if (fields.has(2)) {
                auto count = fields.expect(2);
                validate(ca && !count.empty() && count.size() <= 4 && static_cast<uint8_t>(count[0]) < 128);
                validate(count.size() == 1 || count[0] != 0 || static_cast<uint8_t>(count[1]) >= 128);
                path_length = 0;
                for (auto n : count)
                    path_length = (path_length << 8) | static_cast<uint8_t>(n);
            }
            fields.end();
        } else if (oid == "\x55\x1d\x0f") { // key usage
            auto data = value.expect(3);
            validate(data.size() >= 2 && data.size() <= 3 && static_cast<uint8_t>(data[0]) <= 7);
            validate((static_cast<uint8_t>(data.back()) & ((1u << data[0]) - 1)) == 0);
            usage = static_cast<uint8_t>(data[1]);
            has_usage = true;
        } else if (oid == "\x55\x1d\x25") { // extended key usage
            server_allowed = false;
            auto purposes = value.sequence();
            while (!purposes.data.empty()) {
                auto use = purposes.expect(6);
                if (use == server_use || use == "\x55\x1d\x25\x00"sv)
                    server_allowed = true;
            }
        } else if (oid == "\x55\x1d\x11") { // subjectAltName
            auto san = value.sequence();
            size_t n = 0;
            validate(!san.data.empty());
            while (!san.data.empty()) {
                validate(++n <= 4096);
                auto name = san.next();
                if (name.tag == 130) {
                    validate(!name.body.empty() && name.body.size() <= 253);
                    auto dns = lower(name.body);
                    View suffix = dns;
                    if (suffix.starts_with("*."))
                        suffix.remove_prefix(2);
                    validate(suffix.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-.") ==
                             View::npos);
                    names.push_back(std::move(dns));
                } else if (name.tag == 135) {
                    validate(name.body.size() == 4 || name.body.size() == 16);
                    addresses.push_back(name.body);
                } else
                    validate(!critical);
            }
        } else if (oid == "\x55\x1d\x0e") { // subject key identifier
            subject_id = value.expect(4);
            validate(!subject_id.empty() && !critical);
        } else if (oid == "\x55\x1d\x23") { // authority key identifier
            validate(!critical);
            auto ids = value.sequence();
            if (ids.has(128)) {
                authority_id = ids.expect(128);
                validate(!authority_id.empty());
            }
            if (ids.has(161)) {
                ids.expect(161);
                ids.expect(130);
            }
            ids.end();
        } else {
            // Unsupported constraints can restrict otherwise valid names
            // or paths. Fail closed even if encoded as noncritical.
            validate(!critical && oid != "\x55\x1d\x1e" && oid != "\x55\x1d\x21" && oid != "\x55\x1d\x24" &&
                     oid != "\x55\x1d\x36");
            continue;
        }
        value.end();
    }
}

void Certificate::current() const {
    using namespace std::chrono;
    auto now = duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
    validate(start <= now && now <= end && server_allowed);
}

void Certificate::server(View host) const {
    current();
    validate(!has_usage || (usage & 0x80));
    auto ip_match = [&](Input ip) {
        return std::find(addresses.begin(), addresses.end(), view(ip)) != addresses.end();
    };
    if (auto v4 = ip::ipv4(host))
        validate(ip_match(*v4));
    else if (auto v6 = ip::ipv6(host))
        validate(ip_match(*v6));
    else {
        const auto folded = lower(host);
        validate(!folded.empty() &&
                 folded.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-.") == View::npos);
        validate(std::any_of(names.begin(), names.end(), [&](View n) { return dns_match(n, folded); }));
    }
}

bool Certificate::issued_by(const Certificate& signer, size_t intermediates) const {
    if (!signer.ca || issuer != signer.subject || intermediates > size_t(signer.path_length) ||
        (signer.has_usage && !(signer.usage & 4)) ||
        (!authority_id.empty() && !signer.subject_id.empty() && authority_id != signer.subject_id))
        return false;
    signer.current();
    return signer.key.signature(algorithm, tbs, signature, true);
}
} // namespace hap::rt::lib::net::tls

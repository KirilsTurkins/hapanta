#pragma once
#include "platform/posix/tls/der.hpp"
#include "standard/security/curves.hpp"
#include <climits>

namespace hap::rt::lib::net::tls {
inline constexpr View ec_key_oid = "\x2a\x86\x48\xce\x3d\x02\x01";
inline constexpr View p256_oid = "\x2a\x86\x48\xce\x3d\x03\x01\x07";
inline constexpr View sha256_ec_oid = "\x2a\x86\x48\xce\x3d\x04\x03\x02";
inline constexpr View server_use = "\x2b\x06\x01\x05\x05\x07\x03\x01";
inline constexpr View rsa_key_oid = "\x2a\x86\x48\x86\xf7\x0d\x01\x01\x01";

struct PublicKey {
    std::string first, second;
    bool rsa = false;
    static PublicKey parse(View spki);
    bool signature(unsigned algorithm, View message, View signature, bool certificate = false) const;
};

struct Certificate {
    View der, tbs, issuer, subject, signature, subject_id, authority_id;
    unsigned algorithm = 0;
    int64_t start = 0, end = 0;
    bool ca = false, server_allowed = true;
    int path_length = INT_MAX;
    unsigned usage = 0;
    bool has_usage = false;
    std::vector<std::string> names;
    std::vector<View> addresses;
    PublicKey key;
    explicit Certificate(View encoded);
    void extensions(View body);
    void current() const;
    void server(View host) const;
    bool issued_by(const Certificate& signer, size_t intermediates) const;
};

using Chain = std::vector<std::string>;
struct Identity {
    Chain chain;
    asymmetric::P256Key key;
    explicit Identity(const std::string& config);
    std::string sign(View input) const;
};
struct Trust {
    std::string host;
    Chain roots;
    bool pinned = false, system = false;
    Trust(std::string dns, const std::string& grant, bool project = false);
    PublicKey verify(const Chain& path) const;
};
Chain certificates_from_pem(View pem);
void read_credentials(const std::string& path, std::string& data);
} // namespace hap::rt::lib::net::tls

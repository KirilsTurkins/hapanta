#include "common/byte_pair.hpp"
#include "standard/security/crypto.hpp"
#include <cstring>

namespace hap::rt::lib {
namespace {
using namespace crypto;

struct Digest {
    BCRYPT_ALG_HANDLE hash;
    BCRYPT_ALG_HANDLE mac;
    LPCWSTR name;
    ULONG size;
};
Digest digest(const std::string& id) {
    if (id == "SHA1")
        return {BCRYPT_SHA1_ALG_HANDLE, BCRYPT_HMAC_SHA1_ALG_HANDLE, BCRYPT_SHA1_ALGORITHM, 20};
    if (id == "SHA256")
        return {BCRYPT_SHA256_ALG_HANDLE, BCRYPT_HMAC_SHA256_ALG_HANDLE, BCRYPT_SHA256_ALGORITHM, 32};
    if (id == "SHA384")
        return {BCRYPT_SHA384_ALG_HANDLE, BCRYPT_HMAC_SHA384_ALG_HANDLE, BCRYPT_SHA384_ALGORITHM, 48};
    require(id == "SHA512", "invalid digest");
    return {BCRYPT_SHA512_ALG_HANDLE, BCRYPT_HMAC_SHA512_ALG_HANDLE, BCRYPT_SHA512_ALGORITHM, 64};
}
struct PublicKey {
    BCRYPT_KEY_HANDLE handle{};
    ~PublicKey() {
        if (handle)
            BCryptDestroyKey(handle);
    }
    template <class Header>
    bool load(BCRYPT_ALG_HANDLE algorithm, LPCWSTR format, Header header, Input a, Input b) {
        Bytes blob(sizeof(header));
        std::memcpy(blob.data(), &header, sizeof(header));
        blob.insert(blob.end(), a.begin(), a.end());
        blob.insert(blob.end(), b.begin(), b.end());
        // Do not disable CNG point and key validation.
        return BCryptImportKeyPair(algorithm, nullptr, format, &handle, blob.data(), length(blob), 0) >= 0;
    }
};
// All algorithms go through one CNG call. Key length policy belongs
// to the respective protocol. In particular HKDF permits empty salt.
void mac(BCRYPT_ALG_HANDLE algorithm, Input key, Input data, std::span<uint8_t> out) {
    require(BCryptHash(algorithm, pointer(key), length(key), pointer(data), length(data), out.data(),
                       length(out)) >= 0,
            "system HMAC unavailable");
}

// A positional key selects SHA-256, including when both inputs are
// borrowed. Other digest choices always carry their explicit name.
constexpr size_t mac_width = 32;
void borrowed_mac(std::string_view key, std::string_view data, std::span<uint8_t, mac_width> out) {
    auto bytes = [](std::string_view s) { return Input(reinterpret_cast<const uint8_t*>(s.data()), s.size()); };
    mac(BCRYPT_HMAC_SHA256_ALG_HANDLE, bytes(key), bytes(data), out);
}
} // namespace

extern "C" constinit const standard::BytePair hp_pair_crypto_Mac =
    standard::BytePair::output<mac_width, borrowed_mac>();

HAP_STD(crypto,Mac) {
    const auto data = input(b);
    if (a.kind == Kind::u8) {
        Bytes out(mac_width);
        mac(BCRYPT_HMAC_SHA256_ALG_HANDLE, input(a), data, out);
        return output(std::move(out));
    }
    const auto type = digest(string(field(a, "hash")));
    const auto material = field(a, "key");
    Bytes out(type.size);
    mac(type.mac, input(material), data, out);
    return output(std::move(out));
}

// RFC 7518 uses unsigned big-endian integers and fixed-width R || S,
// matching the CNG public key blobs and ECDSA signature representation.
static V verify(const V& a, const V& b, const std::string& alg, size_t minimum, bool certificate=false) {
    if (alg.size() != 5)
        return flag(false);
    const auto type = digest("SHA" + alg.substr(2));
    const auto message = field(b, "message"), signature = field(b, "signature");
    const auto data = input(message), sig = input(signature);
    PublicKey key;
    BCRYPT_PKCS1_PADDING_INFO pkcs{type.name};
    BCRYPT_PSS_PADDING_INFO pss{type.name, type.size};
    void* padding = nullptr;
    DWORD flags = 0;
    if (alg.starts_with("ES")) {
        const auto first = field(a, "x"), second = field(a, "y");
        const auto x = input(first), y = input(second);
        auto provider = BCRYPT_ECDSA_P256_ALG_HANDLE;
        BCRYPT_ECCKEY_BLOB header{BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32};
        // In X.509 the issuer curve and signature digest are independent.
        // JOSE binds them together in the algorithm identifier.
        auto width=certificate?x.size():(type.size==64?66:type.size);
        if (width == 48) {
            provider = BCRYPT_ECDSA_P384_ALG_HANDLE;
            header = {BCRYPT_ECDSA_PUBLIC_P384_MAGIC, 48};
        } else if (width == 66) {
            provider = BCRYPT_ECDSA_P521_ALG_HANDLE;
            header = {BCRYPT_ECDSA_PUBLIC_P521_MAGIC, 66};
        }
        if (x.size() != header.cbKey || y.size() != x.size() || sig.size() != 2 * x.size() ||
            !key.load(provider, BCRYPT_ECCPUBLIC_BLOB, header, x, y))
            return flag(false);
    } else {
        const auto modulus = field(a, "n"), exponent = field(a, "e");
        const auto n = input(modulus), e = input(exponent);
        if (n.size() < minimum || n.size() > 1024 || sig.size() != n.size() || n.front() < 128 ||
            !(n.back() & 1) || e.empty() || e.size() > 4 || !e.front() || !(e.back() & 1) ||
            (e.size() == 1 && e.front() < 3))
            return flag(false);
        BCRYPT_RSAKEY_BLOB header{BCRYPT_RSAPUBLIC_MAGIC, length(n) * 8, length(e), length(n), 0, 0};
        if (!key.load(BCRYPT_RSA_ALG_HANDLE, BCRYPT_RSAPUBLIC_BLOB, header, e, n))
            return flag(false);
        if (alg.starts_with("PS")) {
            flags = BCRYPT_PAD_PSS;
            padding = &pss;
        } else if (alg.starts_with("RS")) {
            flags = BCRYPT_PAD_PKCS1;
            padding = &pkcs;
        } else
            return flag(false);
    }
    Bytes hash(type.size);
    require(BCryptHash(type.hash, nullptr, 0, pointer(data), length(data), hash.data(), type.size) >= 0,
            "system digest unavailable");
    return flag(BCryptVerifySignature(key.handle, padding, hash.data(), type.size, pointer(sig), length(sig),
                                      flags) >= 0);
}

HAP_STD(x509,Signature) {
    return verify(a, b, string(field(a,"alg")), 256, true);
}

HAP_STD(jwa,CheckSignature) {
    return verify(a, b, string(field(a, "alg")), 256);
}

// Separate verification profile for deployed DKIM keys (RFC 8301).
HAP_STD(crypto,RsaVerify256) {
    return verify(a, b, "RS256", 128);
}

// CNG performs private-key import and PKCS#1 v1.5 signing. The caller
// supplies the SHA-256 digest and unsigned, big-endian key components.
HAP_STD(crypto,RsaSign256) {
    const auto modulus = field(a, "n"), exponent = field(a, "e");
    const auto first = field(a, "p"), second = field(a, "q");
    const auto n = input(modulus), e = input(exponent), p = input(first), q = input(second);
    const auto hash = input(b);
    if (hash.size() != 32 || n.size() < 128 || n.size() > 1024 || e.empty() || e.size() > 4 ||
        p.empty() || q.empty() || p.size() > n.size() || q.size() > n.size())
        return invalid();
    BCRYPT_RSAKEY_BLOB header{BCRYPT_RSAPRIVATE_MAGIC, length(n) * 8, length(e), length(n),
                              length(p), length(q)};
    Bytes blob(sizeof(header) + e.size() + n.size() + p.size() + q.size());
    Wipe wipe{blob.data(), blob.size()};
    std::memcpy(blob.data(), &header, sizeof(header));
    auto dest = blob.data() + sizeof(header);
    for (auto part : {e, n, p, q}) {
        std::memcpy(dest, part.data(), part.size());
        dest += part.size();
    }
    PublicKey key;
    if (BCryptImportKeyPair(BCRYPT_RSA_ALG_HANDLE, nullptr, BCRYPT_RSAPRIVATE_BLOB, &key.handle,
                            blob.data(), length(blob), 0) < 0)
        return invalid();
    BCRYPT_PKCS1_PADDING_INFO padding{BCRYPT_SHA256_ALGORITHM};
    Bytes sig(n.size());
    ULONG written{};
    if (BCryptSignHash(key.handle, &padding, pointer(hash), length(hash), sig.data(), length(sig),
                       &written, BCRYPT_PAD_PKCS1) < 0 || written != sig.size())
        return invalid();
    return tag("bytes", output(std::move(sig)));
}
} // namespace hap::rt::lib

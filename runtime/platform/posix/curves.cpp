#include "standard/security/curves.hpp"
#include "standard/security/prime_curve.hpp"
#include "standard/security/security.hpp"

namespace hap::rt::lib::asymmetric {
namespace {
// RFC 5903 sections 8.1-8.3. Each tuple is p, b, order, Gx, Gy.
const PrimeCurve<32>& curve32() {
    using Word = Integer<8>;
    static const PrimeCurve<32> group(
        Word::hex("FFFFFFFF00000001000000000000000000000000FFFFFFFFFFFFFFFFFFFFFFFF"),
        Word::hex("5AC635D8AA3A93E7B3EBBD55769886BC651D06B0CC53B0F63BCE3C3E27D2604B"),
        Word::hex("FFFFFFFF00000000FFFFFFFFFFFFFFFFBCE6FAADA7179E84F3B9CAC2FC632551"),
        Word::hex("6B17D1F2E12C4247F8BCE6E563A440F277037D812DEB33A0F4A13945D898C296"),
        Word::hex("4FE342E2FE1A7F9B8EE7EB4A7C0F9E162BCE33576B315ECECBB6406837BF51F5"));
    return group;
}

const PrimeCurve<48>& curve48() {
    using Word = Integer<12>;
    static const PrimeCurve<48> group(
        Word::hex("FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFE"
                  "FFFFFFFF0000000000000000FFFFFFFF"),
        Word::hex("B3312FA7E23EE7E4988E056BE3F82D19181D9C6EFE8141120314088F5013875A"
                  "C656398D8A2ED19D2A85C8EDD3EC2AEF"),
        Word::hex("FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFC7634D81F4372DDF"
                  "581A0DB248B0A77AECEC196ACCC52973"),
        Word::hex("AA87CA22BE8B05378EB1C71EF320AD746E1D3B628BA79B9859F741E082542A38"
                  "5502F25DBF55296C3A545E3872760AB7"),
        Word::hex("3617DE4A96262C6F5D9E98BF9292DC29F8F41DBD289A147CE9DA3113B5F0B8C0"
                  "0A60B1CE1D7E819D7A431D7C90EA0E5F"));
    return group;
}

const PrimeCurve<66>& curve66() {
    using Word = Integer<17>;
    static const PrimeCurve<66> group(
        Word::hex("01FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF"
                  "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF"
                  "FFFF"),
        Word::hex("0051953EB9618E1C9A1F929A21A0B68540EEA2DA725B99B315F3B8B489918EF1"
                  "09E156193951EC7E937B1652C0BD3BB1BF073573DF883D2C34F1EF451FD46B50"
                  "3F00"),
        Word::hex("01FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF"
                  "FFFA51868783BF2F966B7FCC0148F709A5D03BB5C9B8899C47AEBB6FB71E9138"
                  "6409"),
        Word::hex("00C6858E06B70404E9CD9E3ECB662395B4429C648139053FB521F828AF606B4D"
                  "3DBAA14B5E77EFE75928FE1DC127A2FFA8DE3348B3C1856A429BF97E7E31C2E5"
                  "BD66"),
        Word::hex("011839296A789A3BC0045C8A5FB42C7D1BD998F54449579B446817AFBD17273E"
                  "662C97EE72995EF42640C550B9013FAD0761353C7086A272C24088BE94769FD1"
                  "6650"));
    return group;
}
} // namespace
P256Key::~P256Key() {
    digest_impl::erase(secret.data(), secret.size());
}
bool P256Key::generate(std::span<uint8_t> share) {
    for (int attempt = 0; attempt < 32; ++attempt) {
        if (!random_bytes(secret))
            break;
        if (curve32().valid_private(secret) && curve32().public_key(secret, share))
            return true;
    }
    digest_impl::erase(secret.data(), secret.size());
    return false;
}
bool P256Key::load(Octets value, std::span<uint8_t> share) {
    if (!curve32().public_key(value, share))
        return false;
    std::copy(value.begin(), value.end(), secret.begin());
    return true;
}
bool P256Key::sign(Octets digest, std::span<uint8_t> signature) const {
    if (digest.size() != 32 || signature.size() != 64 || !curve32().valid_private(secret))
        return false;
    struct Nonce {
        std::array<uint8_t, 32> bytes{};
        ~Nonce() {
            digest_impl::erase(bytes.data(), bytes.size());
        }
    } nonce;
    for (int attempt = 0; attempt < 32; ++attempt) {
        if (!random_bytes(nonce.bytes))
            return false;
        if (curve32().sign(secret, nonce.bytes, digest, signature))
            return true;
    }
    return false;
}
bool P256Key::agree(Octets peer, std::span<uint8_t> shared) const {
    return curve32().agree(secret, peer, shared);
}
bool ecdsa(Octets x, Octets y, Octets digest, Octets signature) {
    switch (x.size()) {
    case 32:
        return curve32().verify(x, y, digest, signature);
    case 48:
        return curve48().verify(x, y, digest, signature);
    case 66:
        return curve66().verify(x, y, digest, signature);
    default:
        return false;
    }
}
} // namespace hap::rt::lib::asymmetric

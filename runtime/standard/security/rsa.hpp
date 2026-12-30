#pragma once
#include "standard/security/montgomery.hpp"
#include <algorithm>
#include <vector>

namespace hap::rt::lib::asymmetric {
// RFC 8017. These profiles use full-byte-width moduli, an odd public
// exponent of up to 32 bits and SHA-256, SHA-384 or SHA-512.
using RsaValue = Integer<256>;
enum class RsaScheme { pkcs1, pss };
inline bool public_components(Octets n, Octets e, size_t minimum) {
    return n.size() >= minimum && n.size() >= 128 && n.size() <= 1024 && n.front() >= 128 && (n.back() & 1) &&
           !e.empty() && e.size() <= 4 && e.front() != 0 && (e.back() & 1) && (e.size() > 1 || e[0] >= 3);
}

inline RsaValue rsa_public(const Montgomery<256>& field, const RsaValue& value, Octets e) {
    auto base = field.encode(value);
    auto result = field.one;
    for (uint8_t byte : e)
        for (unsigned flag = 128; flag; flag >>= 1) {
            result = field.square(result);
            if (byte & flag)
                result = field.mul(result, base);
        }
    return field.decode(result);
}

inline bool pkcs1_encoding(Octets digest, std::span<uint8_t> out) {
    auto size = static_cast<uint8_t>(digest.size());
    const uint8_t oid = size == 32 ? 1 : size == 48 ? 2 : size == 64 ? 3 : 0;
    if (!oid || digest.size() != size)
        return false;
    const uint8_t prefix[]{0x30, static_cast<uint8_t>(17 + size),
                           0x30, 13,
                           6,    9,
                           0x60, 0x86,
                           0x48, 1,
                           0x65, 3,
                           4,    2,
                           oid,  5,
                           0,    4,
                           size};
    if (out.size() < 11 + sizeof(prefix) + size)
        return false;
    const auto at = out.size() - sizeof(prefix) - size;
    out[0] = 0;
    out[1] = 1;
    std::fill(out.begin() + 2, out.begin() + at - 1, 0xff);
    out[at - 1] = 0;
    std::copy(std::begin(prefix), std::end(prefix), out.begin() + at);
    std::copy(digest.begin(), digest.end(), out.end() - size);
    return true;
}

// The PSS profiles of JWA and TLS use a digest-length salt and MGF1
// with the same digest. The unused high bit is checked before unmasking.
template <size_t Bits> bool check_pss(Octets digest, std::span<uint8_t> encoded) {
    using Hash = digest_impl::Digest<digest_impl::Sha2<Bits>>;
    constexpr auto size = Hash::width;
    if (digest.size() != size || encoded.size() < 2 * size + 2 || encoded.back() != 0xbc ||
        (encoded.front() & 0x80))
        return false;
    auto db = encoded.first(encoded.size() - size - 1);
    auto hash = encoded.subspan(db.size(), size);
    for (size_t at = 0; at < db.size(); at += size) {
        uint8_t counter[4]{};
        digest_impl::store_be(counter, static_cast<uint32_t>(at / size));
        Hash h;
        h.update(hash);
        h.update(counter);
        auto mask = h.finish();
        for (size_t i = 0; i < size && at + i < db.size(); ++i)
            db[at + i] ^= mask[i];
    }
    db[0] &= 0x7f;
    const auto prefix = db.first(db.size() - size);
    if (prefix.back() != 1 ||
        !std::all_of(prefix.begin(), prefix.end() - 1, [](uint8_t b) { return b == 0; }))
        return false;
    uint8_t zeros[8]{};
    Hash h;
    h.update(zeros);
    h.update(digest);
    h.update(db.last(size));
    auto expected = h.finish();
    return std::equal(hash.begin(), hash.end(), expected.begin());
}
inline bool rsa_verify(Octets n, Octets e, Octets digest, Octets signature, RsaScheme scheme,
                       size_t minimum = 256) {
    if (!public_components(n, e, minimum) || signature.size() != n.size())
        return false;
    auto value = RsaValue::read(signature);
    auto modulus = RsaValue::read(n);
    if (!value.below(modulus))
        return false;
    Montgomery<256> field(modulus, (n.size() + 3) / 4);
    std::vector<uint8_t> out(n.size());
    rsa_public(field, value, e).write(out);
    if (scheme == RsaScheme::pkcs1) {
        std::vector<uint8_t> expected(out.size());
        return pkcs1_encoding(digest, expected) && expected == out;
    }
    switch (digest.size()) {
    case 32:
        return check_pss<256>(digest, out);
    case 48:
        return check_pss<384>(digest, out);
    case 64:
        return check_pss<512>(digest, out);
    default:
        return false;
    }
}
} // namespace hap::rt::lib::asymmetric

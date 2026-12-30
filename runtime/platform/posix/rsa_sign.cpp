#include "standard/security/crypto.hpp"
#include "standard/security/rsa.hpp"
#include "standard/security/security.hpp"

namespace hap::rt::lib::asymmetric {
namespace {
// The caller provides both private primes. Use full-modulus operations
// and verify with the public key before releasing any signature.
using Extended = Integer<260>; // 8192 bits and 128 bits of exponent blinding

template <size_t A, size_t B>
Extended product(const Integer<A>& a, size_t na, const Integer<B>& b, size_t nb) {
    assert(na + nb <= 260);
    Extended out;
    for (size_t i = 0; i < na; ++i) {
        uint64_t carry = 0;
        for (size_t j = 0; j < nb; ++j) {
            uint64_t t = uint64_t(a[i]) * b[j] + out[i + j] + carry;
            out[i + j] = static_cast<uint32_t>(t);
            carry = t >> 32;
        }
        out[i + nb] = static_cast<uint32_t>(carry);
    }
    return out;
}

// Divide by a public, odd exponent. Fixed iteration count even when
// the private dividend has leading zero words.
uint32_t divide(Extended& quotient, const Extended& dividend, size_t bits, uint32_t e) {
    uint64_t r = 0;
    for (size_t i = bits; i > 0; --i) {
        uint64_t t = (r << 1) | dividend.bit(i - 1);
        uint64_t d = t - e;
        uint64_t below = 0 - (d >> 63);
        r = (d & ~below) | (t & below);
        quotient[(i - 1) / 32] |= uint32_t(1 & ~below) << ((i - 1) % 32);
    }
    return static_cast<uint32_t>(r);
}
constexpr uint32_t pick(uint32_t bit, uint32_t a, uint32_t b) {
    return (a & (0u - bit)) | (b & ~(0u - bit));
}

// Binary extended GCD for the single-word public exponent. In each
// active round one operand loses at least one significant bit.
constexpr uint32_t inverse(uint32_t a, uint32_t e) {
    uint32_t b = e, u = 1, v = 0;
    auto half = [e](uint32_t x) { return static_cast<uint32_t>((uint64_t(x) + (e & (0u - (x & 1)))) >> 1); };
    auto difference = [e](uint32_t x, uint32_t y) {
        uint64_t d = uint64_t(x) - y;
        return static_cast<uint32_t>(d) + (e & (0u - static_cast<uint32_t>(d >> 63)));
    };
    for (unsigned i = 0; i < 64; ++i) {
        const auto odd = a & b & 1u;
        const auto smaller = static_cast<uint32_t>((uint64_t(a) - b) >> 63);
        const auto use_a = (1u ^ (a & 1u)) | (odd & (1u ^ smaller));
        uint32_t next_a = pick(odd, a - b, a) >> 1;
        uint32_t next_b = pick(odd, b - a, b) >> 1;
        uint32_t next_u = half(pick(odd, difference(u, v), u));
        uint32_t next_v = half(pick(odd, difference(v, u), v));
        a = pick(use_a, next_a, a);
        b = pick(use_a, b, next_b);
        u = pick(use_a, next_u, u);
        v = pick(use_a, v, next_v);
    }
    if ((a | b) != 1)
        return 0;
    return pick(a, u, v);
}

bool private_exponent(const Extended& phi, size_t words, uint32_t e, Extended& d) {
    Extended scratch;
    const auto residue = divide(scratch, phi, words * 32, e);
    const auto inv = inverse(residue, e);
    if (!inv)
        return false;
    auto numerator = product(phi, words, Integer<1>::small(e - inv), 1);
    // phi is even, so adding one cannot propagate to the next word.
    ++numerator[0];
    return divide(d, numerator, (words + 1) * 32, e) == 0;
}

Extended blinded_exponent(const Extended& phi, size_t words, Octets random, const Extended& add) {
    auto multiple = Integer<4>::read(random);
    multiple[3] |= 0x80000000u;
    auto out = product(phi, words, multiple, 4);
    uint64_t carry = 0;
    for (size_t i = 0; i < words + 4; ++i) {
        const uint64_t t = uint64_t(out[i]) + add[i] + carry;
        out[i] = static_cast<uint32_t>(t);
        carry = t >> 32;
    }
    return out;
}
} // namespace

bool sign_pkcs1(Octets n, Octets e, Octets first, Octets second, Octets hash, std::span<uint8_t> signature) {
    if (!public_components(n, e, 128) || hash.size() != 32 || signature.size() != n.size() || first.empty() ||
        second.empty() || first.size() >= n.size() || second.size() >= n.size() ||
        first.size() + second.size() > n.size() + 1 || !first.front() || !second.front() ||
        !(first.back() & 1) || !(second.back() & 1))
        return false;
    const size_t words = (n.size() + 3) / 4, left = (first.size() + 3) / 4, right = (second.size() + 3) / 4;
    auto p = RsaValue::read(first), q = RsaValue::read(second);
    if (p.same(q) || !product(p, left, q, right).same(Extended::read(n)))
        return false;
    const auto one = RsaValue::small(1);
    RsaValue::subtract(p, p, one);
    RsaValue::subtract(q, q, one);
    auto phi = product(p, left, q, right);
    Extended d;
    if (!private_exponent(phi, words, Integer<1>::read(e)[0], d))
        return false;
    Montgomery<256> field(RsaValue::read(n), words);

    // Independent message and exponent blinding. Randomness is required
    // even though PKCS#1 v1.5 signatures themselves are deterministic.
    std::array<uint8_t, 1056> buffer{};
    crypto::Wipe wipe{buffer.data(), buffer.size()};
    auto random = std::span(buffer).first(n.size());
    auto masks = std::span(buffer).last(32);
    if (!random_bytes(masks))
        return false;
    RsaValue r;
    for (unsigned attempt = 0;; ++attempt) {
        if (attempt == 128 || !random_bytes(random))
            return false;
        r = RsaValue::read(random);
        if (r.below(field.modulus) && !r.zero())
            break;
    }
    const auto bits = words * 32 + 128;
    auto blinded = blinded_exponent(phi, words, masks.first(16), d);
    auto inverse_power = blinded_exponent(phi, words, masks.last(16), Extended{});
    Extended::subtract(inverse_power, inverse_power, Extended::small(1));
    auto inverse_r = field.power(field.encode(r), inverse_power, bits);
    if (!field.mul(inverse_r, field.encode(r)).same(field.one))
        return false;
    if (!pkcs1_encoding(hash, random))
        return false;
    const auto message = RsaValue::read(random);
    auto input = field.mul(field.encode(message), field.encode(rsa_public(field, r, e)));
    auto signed_value = field.power(input, blinded, bits);
    auto result = field.decode(field.mul(signed_value, inverse_r));
    if (!rsa_public(field, result, e).same(message))
        return false;
    result.write(signature);
    return true;
}
} // namespace hap::rt::lib::asymmetric

namespace hap::rt::lib {
HAP_STD(crypto,RsaSign256) {
    auto modulus = field(a, "n"), exponent = field(a, "e");
    auto first = field(a, "p"), second = field(a, "q");
    auto n = crypto::input(modulus);
    if (n.size() > 1024)
        return invalid();
    Bytes signature(n.size());
    if (!asymmetric::sign_pkcs1(n, crypto::input(exponent), crypto::input(first), crypto::input(second),
                                crypto::input(b), signature))
        return invalid();
    return tag("bytes", crypto::output(std::move(signature)));
}
} // namespace hap::rt::lib

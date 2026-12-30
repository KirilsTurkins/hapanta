#include "standard/security/crypto.hpp"

#include <array>
#include <cstring>

namespace hap::rt::lib {
namespace {
using namespace crypto;
// RFC 8032 section 5.1. Field elements and scalars are represented
// by 16 little-endian 16-bit limbs. They have different moduli.
using Limbs = std::array<uint16_t, 16>;
using Wide = std::array<uint64_t, 32>;
using Encoding = std::array<uint8_t, 32>;
using Hash = std::array<uint8_t, 64>;
constexpr Limbs prime{0xffed, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff,
                      0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0x7fff};
constexpr Limbs order{0xd3ed, 0x5cf5, 0x631a, 0x5812, 0x9cd6, 0xa2f7, 0xf9de, 0x14de,
                      0,      0,      0,      0,      0,      0,      0,      0x1000};

Limbs load(Input bytes) {
    Limbs v;
    std::memcpy(v.data(), bytes.data(), 32);
    return v;
}
Encoding encode(const Limbs& v) {
    Encoding bytes;
    std::memcpy(bytes.data(), v.data(), 32);
    return bytes;
}

Limbs select_limbs(const Limbs& a, const Limbs& b, unsigned bit) {
    const unsigned mask = 0u - bit;
    Limbs out;
    for (size_t i = 0; i < a.size(); ++i)
        out[i] = uint16_t(a[i] ^ ((a[i] ^ b[i]) & mask));
    return out;
}

// Conditional subtraction for inputs below twice the modulus.
Limbs normalize(const Limbs& v, const Limbs& modulus) {
    unsigned borrow = 0;
    Limbs diff;
    for (size_t i = 0; i < v.size(); ++i) {
        const auto d = unsigned(v[i]) - modulus[i] - borrow;
        diff[i] = uint16_t(d);
        borrow = d >> 31;
    }
    return select_limbs(diff, v, borrow);
}
Wide product(const Limbs& a, const Limbs& b) {
    Wide out{};
    for (size_t i = 0; i < a.size(); ++i)
        for (size_t j = 0; j < b.size(); ++j)
            out[i + j] += uint64_t(a[i]) * b[j];
    return out;
}

// Reduce a 512-bit digest or scalar product modulo the group order.
// Each step doubles a reduced residue and adds one input bit.
Limbs scalar(Input data) {
    Limbs r{};
    for (size_t i = data.size() * 8; i-- > 0;) {
        unsigned carry = (data[i / 8] >> (i % 8)) & 1;
        for (auto& limb : r) {
            unsigned next = 2u * limb + carry;
            limb = uint16_t(next);
            carry = next >> 16;
        }
        r = normalize(r, order);
    }
    return r;
}
Limbs response(const Limbs& r, const Limbs& k, const Limbs& secret) {
    auto wide = product(k, secret);
    Wipe wipe{wide.data(), sizeof(wide)};
    for (size_t i = 0; i < r.size(); ++i)
        wide[i] += r[i];
    Hash data;
    Wipe clear{data.data(), data.size()};
    uint64_t carry = 0;
    for (size_t i = 0; i < wide.size(); ++i) {
        carry += wide[i];
        data[2 * i] = uint8_t(carry);
        data[2 * i + 1] = uint8_t(carry >> 8);
        carry >>= 16;
    }
    return scalar(data);
}

struct Field {
    Limbs v;
    bool operator==(const Field&) const = default;
};
constexpr Field one{{1}};
constexpr Field d{{0x78a3, 0x1359, 0x4dca, 0x75eb, 0xd8ab, 0x4141, 0x0a4d, 0x0070, 0xe898, 0x7779, 0x4079,
                   0x8cc7, 0xfe73, 0x2b6f, 0x6cee, 0x5203}};
Field reduce(Wide w) {
    // 2^256 = 38 mod p. Each convolution coefficient is below 2^36.
    // The first pass bounds the wraparound, the second leaves at most
    // one extra top bit, and the third absorbs that final carry.
    for (size_t i = 0; i < 16; ++i)
        w[i] += 38 * w[i + 16];
    for (unsigned pass = 0; pass < 3; ++pass) {
        for (size_t i = 0; i < 15; ++i) {
            w[i + 1] += w[i] >> 16;
            w[i] &= 0xffff;
        }
        w[0] += 19 * (w[15] >> 15);
        w[15] &= 0x7fff;
    }
    Limbs out;
    for (size_t i = 0; i < 16; ++i)
        out[i] = uint16_t(w[i]);
    return {normalize(out, prime)};
}
Field operator+(const Field& a, const Field& b) {
    Wide sum{};
    for (size_t i = 0; i < 16; ++i)
        sum[i] = unsigned(a.v[i]) + b.v[i];
    return reduce(sum);
}
Field operator-(const Field& a, const Field& b) {
    Wide diff{};
    for (size_t i = 0; i < 16; ++i)
        diff[i] = 2u * prime[i] + a.v[i] - b.v[i];
    return reduce(diff);
}
Field operator*(const Field& a, const Field& b) {
    return reduce(product(a.v, b.v));
}
Field power(Field x, const Limbs& exponent) {
    Field result = one;
    for (unsigned i = 255; i-- > 0;) {
        result = result * result;
        if ((exponent[i / 16] >> (i % 16)) & 1)
            result = result * x;
    }
    return result;
}
Field inverse(Field x) {
    auto exponent = prime;
    exponent[0] -= 2;
    return power(x, exponent);
}

// Complete addition in extended Edwards coordinates, XY = ZT.
struct Point {
    Field x, y, z, t;
};
constexpr Point identity{{}, one, one, {}};
Point base_point() {
    constexpr Field x{{0xd51a, 0x8f25, 0x2d60, 0xc956, 0xa7b2, 0x9525, 0xc760, 0x692c, 0xdc5c, 0xfdd6, 0xe231,
                       0xc0a4, 0x53fe, 0xcd6e, 0x36d3, 0x2169}};
    constexpr Field y{{0x6658, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666,
                       0x6666, 0x6666, 0x6666, 0x6666, 0x6666}};
    return {x, y, one, x * y};
}
Point add(const Point& p, const Point& q) {
    const auto a = (p.y - p.x) * (q.y - q.x);
    const auto b = (p.y + p.x) * (q.y + q.x);
    const auto c = (d + d) * p.t * q.t;
    const auto z = p.z * q.z;
    const auto e = b - a, f = z + z - c, g = z + z + c, h = b + a;
    return {e * f, g * h, f * g, e * h};
}
Point multiply(const Point& p, const Limbs& n) {
    Point result = identity;
    for (unsigned i = 256; i-- > 0;) {
        // Both point operations execute for every bit. No secret-indexed tables.
        const auto doubled = add(result, result);
        const auto sum = add(doubled, p);
        auto choose = [&](Field a, Field b) -> Field {
            return {select_limbs(a.v, b.v, (n[i / 16] >> (i % 16)) & 1)};
        };
        result = {choose(doubled.x, sum.x), choose(doubled.y, sum.y), choose(doubled.z, sum.z),
                  choose(doubled.t, sum.t)};
    }
    return result;
}
Encoding compress(const Point& p) {
    const auto scale = inverse(p.z);
    auto y = (p.y * scale).v;
    y[15] |= uint16_t(((p.x * scale).v[0] & 1) << 15);
    return encode(y);
}
Hash sha512(std::initializer_list<Input> parts) {
#ifdef _WIN32
    BCRYPT_HASH_HANDLE handle = nullptr;
    require(BCryptCreateHash(BCRYPT_SHA512_ALG_HANDLE, &handle, nullptr, 0, nullptr, 0, 0) >= 0,
            "system SHA-512 unavailable");
    struct Close {
        BCRYPT_HASH_HANDLE value;
        ~Close() {
            BCryptDestroyHash(value);
        }
    } close{handle};
    for (auto part : parts)
        if (!part.empty())
            require(BCryptHashData(handle, pointer(part), length(part), 0) >= 0, "SHA-512 update failed");
    Hash hash;
    require(BCryptFinishHash(handle, hash.data(), 64, 0) >= 0, "SHA-512 finalization failed");
    return hash;
#else
    digest_impl::Digest<digest_impl::Sha2<512>> hash;
    for (auto part : parts)
        hash.update(part);
    return hash.finish();
#endif
}

V sign(Input seed, std::optional<Input> message) {
    require(seed.size() == 32, "Ed25519 requires a 32-byte seed");
    auto expanded = sha512({seed});
    Wipe clear_seed{expanded.data(), expanded.size()};
    expanded[0] &= 248;
    expanded[31] = (expanded[31] & 63) | 64;
    auto secret = load(expanded);
    Wipe clear_secret{secret.data(), sizeof(secret)};
    const auto key = compress(multiply(base_point(), secret));
    if (!message)
        return output(Bytes(key.begin(), key.end()));
    auto nonce = sha512({Input(expanded).last(32), *message});
    Wipe clear_nonce{nonce.data(), nonce.size()};
    auto r = scalar(nonce);
    Wipe clear_r{r.data(), sizeof(r)};
    const auto point = compress(multiply(base_point(), r));
    const auto k = scalar(sha512({point, key, *message}));
    const auto s = encode(response(r, k, secret));
    Bytes signature(point.begin(), point.end());
    signature.insert(signature.end(), s.begin(), s.end());
    return output(std::move(signature));
}

} // namespace

HAP_STD(crypto,PublicKey) {
    return sign(input(b), std::nullopt);
}
HAP_STD(crypto,Sign) {
    return sign(input(a), input(b));
}
} // namespace hap::rt::lib

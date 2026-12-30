#pragma once
#include "standard/security/montgomery.hpp"
#include <algorithm>

namespace hap::rt::lib::asymmetric {
// NIST curves with a = -3 and cofactor one. All point coordinates are
// Montgomery residues. X/Z, Y/Z are affine coordinates, Z=0 is infinity.
// See RFC 6090 sections 3 and 4 and NIST SP 800-186 section 3.2.
template <size_t Width> class PrimeCurve {
    static constexpr size_t words = (Width + 3) / 4;
    using Field = Montgomery<words>;
    using V = typename Field::Value;
    const Field f, scalars;
    const V b;
    struct Point {
        V x, y, z;
        static Point select(uint32_t bit, const Point& a, const Point& b) {
            return {V::choose(bit, a.x, b.x), V::choose(bit, a.y, b.y), V::choose(bit, a.z, b.z)};
        }
    };
    const Point generator;
    V twice(const V& v) const {
        return f.add(v, v);
    }
    V thrice(const V& v) const {
        return f.add(twice(v), v);
    }
    Point doubled(const Point& p) const {
        auto w = thrice(f.mul(f.sub(p.x, p.z), f.add(p.x, p.z)));
        auto s = twice(f.mul(p.y, p.z));
        auto t = f.mul(p.y, s);
        auto u = twice(f.mul(p.x, t));
        auto h = f.sub(f.square(w), twice(u));
        return {f.mul(h, s), f.sub(f.mul(w, f.sub(u, h)), twice(f.square(t))), f.mul(s, f.square(s))};
    }
    template <bool distinct> Point sum(const Point& p, const Point& q) const {
        auto x = f.mul(p.x, q.z), y = f.mul(p.y, q.z);
        auto z = f.mul(p.z, q.z);
        auto u = f.sub(f.mul(q.y, p.z), y), v = f.sub(f.mul(q.x, p.z), x);
        auto vv = f.square(v), vvv = f.mul(vv, v);
        auto r = f.mul(x, vv);
        auto h = f.sub(f.sub(f.mul(f.square(u), z), vvv), twice(r));
        Point s{f.mul(v, h), f.sub(f.mul(u, f.sub(r, h)), f.mul(vvv, y)), f.mul(vvv, z)};
        if constexpr (!distinct)
            s = Point::select(u.zero() & v.zero(), doubled(p), s);
        s = Point::select(p.z.zero(), q, s);
        return Point::select(q.z.zero(), p, s);
    }
    // The pair is always (kP, (k+1)P) for the prefix k. P is a validated
    // non-identity point. Each bit takes one addition and one doubling.
    Point multiply(const Point& p, const V& scalar) const {
        Point a{{}, f.one, {}}, b = p;
        for (size_t i = Width * 8; i > 0; --i) {
            auto bit = scalar.bit(i - 1);
            auto add = sum<true>(a, b);
            auto dbl = doubled(Point::select(bit, b, a));
            a = Point::select(bit, add, dbl);
            b = Point::select(bit, dbl, add);
        }
        return a;
    }
    bool point(Octets x, Octets y, Point& p) const {
        if (x.size() != Width || y.size() != Width)
            return false;
        auto a = V::read(x), b0 = V::read(y);
        if (!a.below(f.modulus) || !b0.below(f.modulus))
            return false;
        p = {f.encode(a), f.encode(b0), f.one};
        auto rhs = f.add(f.sub(f.mul(f.square(p.x), p.x), thrice(p.x)), b);
        return f.square(p.y).same(rhs) != 0;
    }
    bool scalar_valid(const V& x) const {
        return (x.below(scalars.modulus) & (1u ^ x.zero())) != 0;
    }
    V affine_x(const Point& p) const {
        return f.decode(f.mul(p.x, f.inverse_prime(p.z)));
    }
    // ECDSA takes the leftmost min(hash bits, order bits) bits. P-521
    // always uses a digest of at most 512 bits in these profiles.
    V digest_value(Octets digest) const {
        return scalars.reduce(V::read(digest.first(std::min(digest.size(), Width))));
    }

  public:
    PrimeCurve(const V& p, const V& curve_b, const V& q, const V& gx, const V& gy)
        : f(p), scalars(q), b(f.encode(curve_b)), generator{f.encode(gx), f.encode(gy), f.one} {}

    bool valid_private(Octets secret) const {
        return secret.size() == Width && scalar_valid(V::read(secret));
    }
    bool public_key(Octets secret, std::span<uint8_t> share) const {
        if (share.size() != 1 + 2 * Width || !valid_private(secret))
            return false;
        auto p = multiply(generator, V::read(secret));
        if (p.z.zero())
            return false;
        auto z = f.inverse_prime(p.z);
        share[0] = 4;
        f.decode(f.mul(p.x, z)).write(share.subspan(1, Width));
        f.decode(f.mul(p.y, z)).write(share.last(Width));
        return true;
    }
    bool agree(Octets secret, Octets peer, std::span<uint8_t> result) const {
        Point q;
        if (!valid_private(secret) || peer.size() != 1 + 2 * Width || peer[0] != 4 ||
            result.size() != Width || !point(peer.subspan(1, Width), peer.last(Width), q))
            return false;
        auto shared = multiply(q, V::read(secret));
        if (shared.z.zero())
            return false;
        affine_x(shared).write(result);
        return true;
    }
    // FIPS 186-5 section 6.4.1. Each nonce is sampled by the host from
    // the same nonzero interval as the signing key and used exactly once.
    bool sign(Octets secret, Octets nonce, Octets digest, std::span<uint8_t> signature) const {
        if (!valid_private(secret) || !valid_private(nonce) || digest.empty() || digest.size() > 64 ||
            signature.size() != 2 * Width)
            return false;
        const auto k = V::read(nonce);
        const auto p = multiply(generator, k);
        if (p.z.zero())
            return false;
        const auto r = scalars.reduce(affine_x(p));
        const auto kr = scalars.inverse_prime(scalars.encode(k));
        const auto dr = scalars.mul(scalars.encode(V::read(secret)), r);
        const auto s = scalars.mul(kr, scalars.add(digest_value(digest), dr));
        if (r.zero() | s.zero())
            return false;
        r.write(signature.first(Width));
        s.write(signature.last(Width));
        return true;
    }
    bool verify(Octets x, Octets y, Octets digest, Octets signature) const {
        Point q;
        if (digest.empty() || digest.size() > 64 || signature.size() != 2 * Width || !point(x, y, q))
            return false;
        auto r = V::read(signature.first(Width)), s = V::read(signature.last(Width));
        if (!scalar_valid(r) || !scalar_valid(s))
            return false;
        auto w = scalars.inverse_prime(scalars.encode(s));
        // Multiplication by a Montgomery residue cancels the scale of w.
        auto u = scalars.mul(w, digest_value(digest));
        auto v = scalars.mul(w, r);
        auto p = sum<false>(multiply(generator, u), multiply(q, v));
        return !p.z.zero() && scalars.reduce(affine_x(p)).same(r);
    }
};
} // namespace hap::rt::lib::asymmetric

#include "platform/posix/aead.hpp"
#include <array>
#include <bit>
#include <cstring>

// RFC 8439, sections 2.3, 2.5 and 2.8. The counter-zero block only
// supplies the authenticator. Plaintext is released after tag verification.
namespace hap::rt::lib::crypto {
namespace {
static_assert(std::endian::native == std::endian::little);
using Words = std::array<uint32_t, 16>;
void quarter(uint32_t& a, uint32_t& b, uint32_t& c, uint32_t& d) {
    a += b;
    d = std::rotl(d ^ a, 16);
    c += d;
    b = std::rotl(b ^ c, 12);
    a += b;
    d = std::rotl(d ^ a, 8);
    c += d;
    b = std::rotl(b ^ c, 7);
}
void block(Input key, Input nonce, uint32_t counter, Words& out) {
    Words state{0x61707865, 0x3320646e, 0x79622d32, 0x6b206574};
    Wipe wipe{state.data(), sizeof(state)};
    std::memcpy(state.data() + 4, key.data(), 32);
    state[12] = counter;
    std::memcpy(state.data() + 13, nonce.data(), 12);
    out = state;
    for (int round = 0; round < 10; ++round) {
        for (int i = 0; i < 4; ++i)
            quarter(out[i], out[i + 4], out[i + 8], out[i + 12]);
        for (int i = 0; i < 4; ++i)
            quarter(out[i], out[4 + (i + 1) % 4], out[8 + (i + 2) % 4], out[12 + (i + 3) % 4]);
    }
    for (size_t i = 0; i < out.size(); ++i)
        out[i] += state[i];
}
void transform(Input key, Input nonce, Input data, Mutable out) {
    Words mask{};
    Wipe wipe{mask.data(), sizeof(mask)};
    uint32_t counter = 1;
    while (!data.empty()) {
        block(key, nonce, counter++, mask);
        auto n = std::min(data.size(), sizeof(mask));
        auto bytes = reinterpret_cast<const uint8_t*>(mask.data());
        for (size_t i = 0; i < n; ++i)
            out[i] = data[i] ^ bytes[i];
        data = data.subspan(n);
        out = out.subspan(n);
    }
}
using Limbs = std::array<uint64_t, 5>;
constexpr uint64_t mask26 = (1u << 26) - 1;
Limbs unpack(const uint8_t* src) {
    uint64_t halves[2];
    std::memcpy(halves, src, 16);
    return {halves[0] & mask26, (halves[0] >> 26) & mask26, ((halves[0] >> 52) | (halves[1] << 12)) & mask26,
            (halves[1] >> 14) & mask26, halves[1] >> 40};
}
void carry(Limbs& limbs) {
    for (size_t i = 0; i < 4; ++i) {
        limbs[i + 1] += limbs[i] >> 26;
        limbs[i] &= mask26;
    }
    limbs[0] += 5 * (limbs[4] >> 26);
    limbs[4] &= mask26;
}
class Poly {
    Limbs r{}, h{};
    uint64_t s[2]{};
    void absorb(const uint8_t* src) {
        auto v = unpack(src);
        v[4] |= uint64_t{1} << 24;
        for (size_t i = 0; i < 5; ++i)
            v[i] += h[i];
        h.fill(0);
        // 2^130 is congruent to 5 modulo the Poly1305 prime.
        for (size_t i = 0; i < 5; ++i)
            for (size_t j = 0; j < 5; ++j)
                h[(i + j) % 5] += v[i] * r[j] * (i + j >= 5 ? 5 : 1);
        carry(h);
        carry(h);
        erase(v.data(), sizeof(v));
    }

  public:
    explicit Poly(Words& one_time) {
        one_time[0] &= 0x0fffffff;
        for (size_t i = 1; i < 4; ++i)
            one_time[i] &= 0x0ffffffc;
        r = unpack(reinterpret_cast<const uint8_t*>(one_time.data()));
        std::memcpy(s, one_time.data() + 4, 16);
    }
    ~Poly() {
        erase(this, sizeof(*this));
    }
    void padded(Input data) {
        while (data.size() >= 16) {
            absorb(data.data());
            data = data.subspan(16);
        }
        if (!data.empty()) {
            uint8_t tail[16]{};
            std::memcpy(tail, data.data(), data.size());
            absorb(tail);
        }
    }
    void finish(uint64_t aad, uint64_t data, Mutable tag) {
        uint64_t sizes[2]{aad, data};
        absorb(reinterpret_cast<const uint8_t*>(sizes));
        carry(h);
        // Select the canonical residue without branching on key material.
        auto reduced = h;
        uint64_t c = 5;
        for (auto& limb : reduced) {
            limb += c;
            c = limb >> 26;
            limb &= mask26;
        }
        auto mask = uint64_t{0} - c;
        for (size_t i = 0; i < 5; ++i)
            h[i] = (h[i] & ~mask) | (reduced[i] & mask);
        erase(reduced.data(), sizeof(reduced));
        uint64_t low = h[0] | (h[1] << 26) | (h[2] << 52);
        uint64_t high = (h[2] >> 12) | (h[3] << 14) | (h[4] << 40);
        low += s[0];
        high += s[1] + (low < s[0]);
        std::memcpy(tag.data(), &low, 8);
        std::memcpy(tag.data() + 8, &high, 8);
    }
};
} // namespace
bool chacha(Input key, Input nonce, Input aad, Input input, Mutable out, Input expected, Mutable generated) {
    Words first{};
    Wipe wipe{first.data(), sizeof(first)};
    block(key, nonce, 0, first);
    Poly tag(first);
    tag.padded(aad);
    if (expected.empty()) {
        transform(key, nonce, input, out);
        tag.padded(out);
        tag.finish(aad.size(), input.size(), generated);
    } else {
        tag.padded(input);
        std::array<uint8_t, 16> check{};
        tag.finish(aad.size(), input.size(), check);
        if (!valid_tag(expected, check))
            return false;
        transform(key, nonce, input, out);
    }
    return true;
}
} // namespace hap::rt::lib::crypto

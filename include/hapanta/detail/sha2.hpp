#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>

namespace hap::digest_impl {
using Input = std::span<const uint8_t>;
// Intermediate HMAC pads and chaining state can contain private material.
inline void erase(void* data, size_t n) noexcept {
    auto p = static_cast<volatile uint8_t*>(data);
    while (n--)
        *p++ = 0;
}

template <class T> inline T load_be(const uint8_t* src) noexcept {
    T word = 0;
    for (size_t i = 0; i < sizeof(T); ++i)
        word = static_cast<T>((word << 8) | src[i]);
    return word;
}
template <class T> inline void store_be(uint8_t* dst, T word) noexcept {
    for (size_t i = sizeof(T); i > 0; --i) {
        dst[i - 1] = static_cast<uint8_t>(word);
        word >>= 8;
    }
}

// The SHA-256 constants are the upper halves of the first 64 SHA-512
// constants. SHA-384 uses SHA-512 with a different IV and output length.
// FIPS 180-4, sections 4.2, 5 and 6.
inline constexpr std::array<uint64_t, 80> constants{
    0x428a2f98d728ae22, 0x7137449123ef65cd, 0xb5c0fbcfec4d3b2f, 0xe9b5dba58189dbbc, 0x3956c25bf348b538,
    0x59f111f1b605d019, 0x923f82a4af194f9b, 0xab1c5ed5da6d8118, 0xd807aa98a3030242, 0x12835b0145706fbe,
    0x243185be4ee4b28c, 0x550c7dc3d5ffb4e2, 0x72be5d74f27b896f, 0x80deb1fe3b1696b1, 0x9bdc06a725c71235,
    0xc19bf174cf692694, 0xe49b69c19ef14ad2, 0xefbe4786384f25e3, 0x0fc19dc68b8cd5b5, 0x240ca1cc77ac9c65,
    0x2de92c6f592b0275, 0x4a7484aa6ea6e483, 0x5cb0a9dcbd41fbd4, 0x76f988da831153b5, 0x983e5152ee66dfab,
    0xa831c66d2db43210, 0xb00327c898fb213f, 0xbf597fc7beef0ee4, 0xc6e00bf33da88fc2, 0xd5a79147930aa725,
    0x06ca6351e003826f, 0x142929670a0e6e70, 0x27b70a8546d22ffc, 0x2e1b21385c26c926, 0x4d2c6dfc5ac42aed,
    0x53380d139d95b3df, 0x650a73548baf63de, 0x766a0abb3c77b2a8, 0x81c2c92e47edaee6, 0x92722c851482353b,
    0xa2bfe8a14cf10364, 0xa81a664bbc423001, 0xc24b8b70d0f89791, 0xc76c51a30654be30, 0xd192e819d6ef5218,
    0xd69906245565a910, 0xf40e35855771202a, 0x106aa07032bbd1b8, 0x19a4c116b8d2d0c8, 0x1e376c085141ab53,
    0x2748774cdf8eeb99, 0x34b0bcb5e19b48a8, 0x391c0cb3c5c95a63, 0x4ed8aa4ae3418acb, 0x5b9cca4f7763e373,
    0x682e6ff3d6b2b8a3, 0x748f82ee5defb2fc, 0x78a5636f43172f60, 0x84c87814a1f0ab72, 0x8cc702081a6439ec,
    0x90befffa23631e28, 0xa4506cebde82bde9, 0xbef9a3f7b2c67915, 0xc67178f2e372532b, 0xca273eceea26619c,
    0xd186b8c721c0c207, 0xeada7dd6cde0eb1e, 0xf57d4f7fee6ed178, 0x06f067aa72176fba, 0x0a637dc5a2c898a6,
    0x113f9804bef90dae, 0x1b710b35131c471b, 0x28db77f523047d84, 0x32caab7b40c72493, 0x3c9ebe0a15c9bebc,
    0x431d67c49c100d4c, 0x4cc5d4becb3e42b6, 0x597f299cfc657e2a, 0x5fcb6fab3ad6faec, 0x6c44198c4a475817};

template <size_t bits> struct Sha2 {
    static constexpr bool little_endian = false;
    static_assert(bits == 256 || bits == 384 || bits == 512);
    using Word = std::conditional_t<bits == 256, uint32_t, uint64_t>;
    static constexpr bool wide = bits != 256;
    static constexpr size_t width = bits / 8;
    static constexpr size_t block = 16 * sizeof(Word);
    static constexpr size_t length = 2 * sizeof(Word);
    static constexpr size_t rounds = wide ? 80 : 64;
    static constexpr Word truncate(uint64_t word) {
        return static_cast<Word>(word >> (wide ? 0 : 32));
    }
    static constexpr auto k = []() {
        std::array<Word, rounds> words{};
        for (size_t i = 0; i < rounds; ++i)
            words[i] = truncate(constants[i]);
        return words;
    }();
    std::array<Word, 8> state = []() {
        if constexpr (bits == 384)
            return std::array<Word, 8>{0xcbbb9d5dc1059ed8, 0x629a292a367cd507, 0x9159015a3070dd17,
                                       0x152fecd8f70e5939, 0x67332667ffc00b31, 0x8eb44a8768581511,
                                       0xdb0c2e0d64f98fa7, 0x47b5481dbefa4fa4};
        else
            return std::array<Word, 8>{truncate(0x6a09e667f3bcc908), truncate(0xbb67ae8584caa73b),
                                       truncate(0x3c6ef372fe94f82b), truncate(0xa54ff53a5f1d36f1),
                                       truncate(0x510e527fade682d1), truncate(0x9b05688c2b3e6c1f),
                                       truncate(0x1f83d9abfb41bd6b), truncate(0x5be0cd19137e2179)};
    }();
    void absorb(const uint8_t* input) noexcept {
        auto [a, b, c, d, e, f, g, h] = state;
        Word w[16];
        for (size_t i = 0; i < rounds; ++i) {
            auto& word = w[i & 15];
            if (i < 16)
                word = load_be<Word>(input + i * sizeof(Word));
            else {
                auto first = w[(i - 15) & 15], last = w[(i - 2) & 15];
                Word s0 = std::rotr(first, wide ? 1 : 7) ^ std::rotr(first, wide ? 8 : 18) ^
                          (first >> (wide ? 7 : 3));
                Word s1 = std::rotr(last, wide ? 19 : 17) ^ std::rotr(last, wide ? 61 : 19) ^
                          (last >> (wide ? 6 : 10));
                word += s0 + w[(i - 7) & 15] + s1;
            }
            Word top =
                std::rotr(e, wide ? 14 : 6) ^ std::rotr(e, wide ? 18 : 11) ^ std::rotr(e, wide ? 41 : 25);
            Word left =
                std::rotr(a, wide ? 28 : 2) ^ std::rotr(a, wide ? 34 : 13) ^ std::rotr(a, wide ? 39 : 22);
            Word t = h + top + (g ^ (e & (f ^ g))) + k[i] + word;
            Word u = left + ((a & b) | (c & (a | b)));
            h = g;
            g = f;
            f = e;
            e = d + t;
            d = c;
            c = b;
            b = a;
            a = t + u;
        }
        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
        state[5] += f;
        state[6] += g;
        state[7] += h;
        erase(w, sizeof(w));
    }
};

// Fixed-state incremental hashing. Buffers only the final partial block.
// `finish` is terminal. Lengths in Hapanta fit the host address space.
template <class Algorithm> class Digest {
    Algorithm algorithm;
    static constexpr size_t block = Algorithm::block;
    std::array<uint8_t, block> buffer{};
    uint64_t bytes = 0;

  public:
    static constexpr size_t width = Algorithm::width;
    using Output = std::array<uint8_t, width>;
    ~Digest() {
        erase(this, sizeof(*this));
    }
    void update(Input input) noexcept {
        if (input.empty())
            return;
        size_t used = bytes % block;
        bytes += input.size();
        if (used) {
            size_t take = std::min(block - used, input.size());
            std::memcpy(buffer.data() + used, input.data(), take);
            input = input.subspan(take);
            if (used + take != block)
                return;
            algorithm.absorb(buffer.data());
        }
        while (input.size() >= block) {
            algorithm.absorb(input.data());
            input = input.subspan(block);
        }
        if (!input.empty())
            std::memcpy(buffer.data(), input.data(), input.size());
    }
    void finish(uint8_t* out) noexcept {
        size_t used = bytes % block;
        buffer[used++] = 0x80;
        if (used > block - Algorithm::length) {
            std::fill(buffer.begin() + used, buffer.end(), 0);
            algorithm.absorb(buffer.data());
            used = 0;
        }
        std::fill(buffer.begin() + used, buffer.end(), 0);
        if constexpr (Algorithm::length == 16)
            store_be(buffer.data() + block - 16, bytes >> 61);
        if constexpr (Algorithm::little_endian) {
            static_assert(std::endian::native == std::endian::little);
            uint64_t bits = bytes << 3;
            std::memcpy(buffer.data() + block - 8, &bits, 8);
        } else
            store_be(buffer.data() + block - 8, bytes << 3);
        algorithm.absorb(buffer.data());
        using Word = typename Algorithm::Word;
        if constexpr (Algorithm::little_endian)
            std::memcpy(out, algorithm.state.data(), width);
        else
            for (size_t i = 0; i < width / sizeof(Word); ++i)
                store_be(out + i * sizeof(Word), algorithm.state[i]);
    }
    Output finish() noexcept {
        Output value{};
        finish(value.data());
        return value;
    }
};
template <class Algorithm> inline void digest(Input input, uint8_t* result) noexcept {
    Digest<Algorithm> hash;
    hash.update(input);
    hash.finish(result);
}
template <class Algorithm> inline void mac(Input key, Input data, uint8_t* result) noexcept {
    std::array<uint8_t, Algorithm::block> pad{};
    if (key.size() > pad.size())
        digest<Algorithm>(key, pad.data());
    else if (!key.empty())
        std::memcpy(pad.data(), key.data(), key.size());
    for (auto& byte : pad)
        byte ^= 0x36;
    Digest<Algorithm> inner, outer;
    inner.update(pad);
    inner.update(data);
    auto middle = inner.finish();
    for (auto& byte : pad)
        byte ^= 0x36 ^ 0x5c;
    outer.update(pad);
    outer.update(middle);
    outer.finish(result);
    erase(pad.data(), pad.size());
    erase(middle.data(), middle.size());
}
} // namespace hap::digest_impl

#pragma once
#include <hapanta/detail/sha2.hpp>

// Compatibility with the checksums in existing file and wire formats.
// New receipts and content identities use SHA-256.
namespace hap::digest_impl {
struct Sha1 {
    static constexpr bool little_endian = false;
    using Word = uint32_t;
    static constexpr size_t width = 20, block = 64, length = 8;
    std::array<Word, 5> state{0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
    void absorb(const uint8_t* input) noexcept {
        auto [a, b, c, d, e] = state;
        Word w[16];
        constexpr Word constants1[] = {0x5a827999, 0x6ed9eba1, 0x8f1bbcdc, 0xca62c1d6};
        for (size_t i = 0; i < 80; ++i) {
            auto& word = w[i & 15];
            if (i < 16)
                word = load_be<Word>(input + 4 * i);
            else
                word = std::rotl(word ^ w[(i - 3) & 15] ^ w[(i - 8) & 15] ^ w[(i - 14) & 15], 1);
            Word mix = i < 20              ? (d ^ (b & (c ^ d)))
                       : i >= 40 && i < 60 ? ((b & c) | (d & (b | c)))
                                           : b ^ c ^ d;
            Word next = std::rotl(a, 5) + mix + e + word + constants1[i / 20];
            e = d;
            d = c;
            c = std::rotl(b, 30);
            b = a;
            a = next;
        }
        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
        erase(w, sizeof(w));
    }
};
struct Md5 {
    using Word = uint32_t;
    static constexpr size_t width = 16, block = 64, length = 8;
    static constexpr bool little_endian = true;
    std::array<Word, 4> state{0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    void absorb(const uint8_t* input) noexcept {
        static constexpr Word sine[] = {
            0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
            0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
            0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
            0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
            0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
            0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
            0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
            0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
        constexpr int shifts[][4] = {{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
        Word data[16];
        std::memcpy(data, input, sizeof(data));
        auto [a, b, c, d] = state;
        for (unsigned i = 0; i < 64; ++i) {
            unsigned round = i / 16;
            Word f;
            unsigned word;
            switch (round) {
            case 0:
                f = d ^ (b & (c ^ d));
                word = i;
                break;
            case 1:
                f = c ^ (d & (b ^ c));
                word = 5 * i + 1;
                break;
            case 2:
                f = b ^ c ^ d;
                word = 3 * i + 5;
                break;
            default:
                f = c ^ (b | ~d);
                word = 7 * i;
                break;
            }
            Word next = b + std::rotl(a + f + data[word & 15] + sine[i], shifts[round][i & 3]);
            a = d;
            d = c;
            c = b;
            b = next;
        }
        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        erase(data, sizeof(data));
    }
};
} // namespace hap::digest_impl

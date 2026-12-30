#pragma once
#include "platform/posix/aead.hpp"
#include <array>
#include <bit>
#include <cstring>
#if defined(__x86_64__)
#include <wmmintrin.h>
#elif defined(__aarch64__) && defined(__ARM_FEATURE_AES)
#include <arm_neon.h>
#endif

namespace hap::rt::lib::crypto::aes {
// FIPS 197. Round keys use the same byte order as the input block.
// No secret-indexed substitution tables, including during expansion.
using Block = std::array<uint8_t, 16>;
inline uint8_t twice(uint8_t x) {
    return static_cast<uint8_t>((x << 1) ^ (0x1b & -(x >> 7)));
}
inline uint8_t multiply(uint8_t a, uint8_t b) {
    uint8_t product = 0;
    for (unsigned i = 0; i < 8; i++) {
        product ^= a & -(b & 1);
        b >>= 1;
        a = twice(a);
    }
    return product;
}
inline uint8_t substitute(uint8_t x) {
    uint8_t s = multiply(x, x);
    uint8_t y = s;
    for (int i = 0; i < 6; ++i) {
        s = multiply(s, s);
        y = multiply(y, s);
    }
    return y ^ std::rotl(y, 1) ^ std::rotl(y, 2) ^ std::rotl(y, 3) ^ std::rotl(y, 4) ^ 0x63;
}
inline void add(Block& v, const uint8_t* key) {
    for (size_t i = 0; i < 16; ++i)
        v[i] ^= key[i];
}
inline void mix(uint8_t* col) {
    uint8_t all = col[0] ^ col[1] ^ col[2] ^ col[3], top = col[0];
    for (size_t i = 0; i < 3; ++i)
        col[i] ^= all ^ twice(col[i] ^ col[i + 1]);
    col[3] ^= all ^ twice(col[3] ^ top);
}
class Key {
    alignas(16) std::array<uint8_t, 240> schedule{};
    unsigned rounds;
    void software(Block& block) const {
        add(block, schedule.data());
        Block shifted{};
        for (unsigned round = 1; round <= rounds; round++) {
            for (unsigned i = 0; i < 16; ++i)
                shifted[i] = substitute(block[(i + 4 * (i % 4)) % 16]);
            if (round != rounds)
                for (unsigned i = 0; i < 16; i += 4)
                    mix(shifted.data() + i);
            add(shifted, schedule.data() + 16 * round);
            block = shifted;
        }
        erase(shifted.data(), shifted.size());
    }
#if defined(__x86_64__)
    bool accelerated = __builtin_cpu_supports("aes");
    __attribute__((target("aes,sse2"))) void hardware(Block& block) const {
        auto load = [&](unsigned i) {
            return _mm_load_si128(reinterpret_cast<const __m128i*>(schedule.data() + 16 * i));
        };
        auto value = _mm_xor_si128(_mm_loadu_si128(reinterpret_cast<const __m128i*>(block.data())), load(0));
        for (unsigned i = 1; i < rounds; ++i)
            value = _mm_aesenc_si128(value, load(i));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(block.data()), _mm_aesenclast_si128(value, load(rounds)));
    }
    __attribute__((target("aes,sse2"))) static void sub_word(uint8_t* word) {
        int value;
        std::memcpy(&value, word, 4);
        // Equal columns leave ShiftRows with no effect.
        auto row = _mm_set1_epi32(value);
        value = _mm_cvtsi128_si32(_mm_aesenclast_si128(row, _mm_setzero_si128()));
        std::memcpy(word, &value, 4);
    }
#elif defined(__aarch64__) && defined(__ARM_FEATURE_AES)
    void hardware(Block& block) const {
        auto v = vld1q_u8(block.data());
        for (unsigned i = 0; i + 1 < rounds; ++i)
            v = vaesmcq_u8(vaeseq_u8(v, vld1q_u8(schedule.data() + 16 * i)));
        v = vaeseq_u8(v, vld1q_u8(schedule.data() + 16 * (rounds - 1)));
        vst1q_u8(block.data(), veorq_u8(v, vld1q_u8(schedule.data() + 16 * rounds)));
    }
#endif
    void substitute_word(uint8_t (&word)[4]) const {
#if defined(__x86_64__)
        if (accelerated) {
            sub_word(word);
            return;
        }
#endif
        for (auto& x : word)
            x = substitute(x);
    }

  public:
    explicit Key(Input key) : rounds(static_cast<unsigned>(6 + key.size() / 4)) {
        require(key.size() == 16 || key.size() == 24 || key.size() == 32, "invalid AES key width");
        std::memcpy(schedule.data(), key.data(), key.size());
        uint8_t rcon = 1, word[4];
        for (size_t i = key.size(); i < 16 * (rounds + 1); i += 4) {
            std::memcpy(word, schedule.data() + i - 4, 4);
            if (i % key.size() == 0) {
                std::rotate(word, word + 1, word + 4);
                substitute_word(word);
                word[0] ^= rcon;
                rcon = twice(rcon);
            } else if (key.size() == 32 && i % 32 == 16)
                substitute_word(word);
            for (size_t j = 0; j < 4; ++j)
                schedule[i + j] = schedule[i + j - key.size()] ^ word[j];
        }
        erase(word, sizeof(word));
    }
    Key(const Key&) = delete;
    ~Key() {
        erase(schedule.data(), schedule.size());
    }
    void encrypt(Block& block) const {
#if defined(__x86_64__)
        if (accelerated) {
            hardware(block);
            return;
        }
#elif defined(__aarch64__) && defined(__ARM_FEATURE_AES)
        hardware(block);
        return;
#endif
        software(block);
    }
};
} // namespace hap::rt::lib::crypto::aes

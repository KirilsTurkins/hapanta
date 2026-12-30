#include "standard/security/crypto.hpp"

#include <array>
#include <bit>
#include <cstring>

namespace hap::rt::lib {
namespace {
using namespace crypto;
using Word = uint64_t;
using Block = std::array<Word, 128>;
using Row = std::array<Word, 16>;
using Digest = std::array<Word, 8>;
static_assert(std::endian::native == std::endian::little);

// BLAKE2b (RFC 7693) and Argon2's permutation use the same column
// and diagonal schedule. Only Argon2 adds products of the low halves.
template <bool argon> void mix(Word& a, Word& b, Word& c, Word& d, Word x, Word y) {
    auto add = [](Word u, Word v) {
        if constexpr (argon)
            return u + v + 2ULL * uint32_t(u) * uint32_t(v);
        else
            return u + v;
    };
    a = add(a, b) + x;
    d = std::rotr(d ^ a, 32);
    c = add(c, d);
    b = std::rotr(b ^ c, 24);
    a = add(a, b) + y;
    d = std::rotr(d ^ a, 16);
    c = add(c, d);
    b = std::rotr(b ^ c, 63);
}

template <bool argon> void permute(Word* v, const Word* m = nullptr, const uint8_t* order = nullptr) {
    auto message = [&]([[maybe_unused]] size_t i) -> Word {
        if constexpr (argon)
            return 0;
        else
            return m[order[i]];
    };
    for (size_t i = 0; i < 4; ++i)
        mix<argon>(v[i], v[i + 4], v[i + 8], v[i + 12], message(2 * i), message(2 * i + 1));
    for (size_t i = 0; i < 4; ++i)
        mix<argon>(v[i], v[4 + (i + 1) % 4], v[8 + (i + 2) % 4], v[12 + (i + 3) % 4], message(8 + 2 * i),
                   message(9 + 2 * i));
}

constexpr Digest iv{0x6a09e667f3bcc908, 0xbb67ae8584caa73b, 0x3c6ef372fe94f82b, 0xa54ff53a5f1d36f1,
                    0x510e527fade682d1, 0x9b05688c2b3e6c1f, 0x1f83d9abfb41bd6b, 0x5be0cd19137e2179};
constexpr uint8_t sigma[10][16] = {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15},
                                   {14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3},
                                   {11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4},
                                   {7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8},
                                   {9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13},
                                   {2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9},
                                   {12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11},
                                   {13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10},
                                   {6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5},
                                   {10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0}};

struct Blake2b {
    Digest state = iv;
    Row buffer{};
    Word total = 0;
    size_t used = 0;
    explicit Blake2b(size_t size) {
        state[0] ^= 0x01010000 ^ size;
    }
    ~Blake2b() {
        crypto::erase(this, sizeof(*this));
    }

    void compress(bool last) {
        Row v;
        std::copy(state.begin(), state.end(), v.begin());
        std::copy(iv.begin(), iv.end(), v.begin() + 8);
        v[12] ^= total;
        if (last)
            v[14] = ~v[14];
        for (size_t i = 0; i < 12; ++i)
            permute<false>(v.data(), buffer.data(), sigma[i % 10]);
        for (size_t i = 0; i < 8; ++i)
            state[i] ^= v[i] ^ v[i + 8];
        crypto::erase(v.data(), sizeof(v));
    }
    void update(Input data) {
        while (!data.empty()) {
            if (used == sizeof(buffer)) {
                compress(false);
                used = 0;
            }
            const auto n = std::min(sizeof(buffer) - used, data.size());
            std::memcpy(reinterpret_cast<uint8_t*>(buffer.data()) + used, data.data(), n);
            used += n;
            total += n;
            data = data.subspan(n);
        }
    }
    void number(uint32_t n) {
        update({reinterpret_cast<const uint8_t*>(&n), 4});
    }
    void finish(std::span<uint8_t> result) {
        std::memset(reinterpret_cast<uint8_t*>(buffer.data()) + used, 0, sizeof(buffer) - used);
        compress(true);
        std::memcpy(result.data(), state.data(), result.size());
    }
};

// RFC 9106 section 3.3, variable-length hash H'.
void expand(Input data, std::span<uint8_t> result) {
    Blake2b initial(std::min<size_t>(64, result.size()));
    initial.number(static_cast<uint32_t>(result.size()));
    initial.update(data);
    if (result.size() <= 64)
        return initial.finish(result);
    std::array<uint8_t, 64> chain;
    Wipe wipe{chain.data(), chain.size()};
    initial.finish(chain);
    for (;;) {
        std::copy_n(chain.begin(), 32, result.begin());
        result = result.subspan(32);
        Blake2b next(std::min<size_t>(64, result.size()));
        next.update(chain);
        if (result.size() <= 64)
            return next.finish(result);
        next.finish(chain);
    }
}

// Compress eight rows then eight columns of 128-bit cells.
void fill_block(Block& dst, const Block& prev, const Block& ref, bool accumulate) {
    Block work;
    for (size_t i = 0; i < 128; ++i) {
        work[i] = prev[i] ^ ref[i];
        dst[i] = work[i] ^ (accumulate ? dst[i] : 0);
    }
    for (size_t row = 0; row < 128; row += 16)
        permute<true>(&work[row]);
    Row column;
    for (size_t col = 0; col < 16; col += 2) {
        for (size_t i = 0; i < 16; ++i)
            column[i] = work[col + 16 * (i / 2) + i % 2];
        permute<true>(column.data());
        for (size_t i = 0; i < 16; ++i)
            dst[col + 16 * (i / 2) + i % 2] ^= column[i];
    }
    crypto::erase(work.data(), sizeof(work));
    crypto::erase(column.data(), sizeof(column));
}

enum Variant : uint32_t { dependent, independent, hybrid };

struct Matrix {
    Variant type;
    uint32_t passes, lanes, segment;
    std::vector<Block> blocks;
    ~Matrix() {
        crypto::erase(blocks.data(), blocks.size() * sizeof(Block));
    }

    void initialize(std::array<uint8_t, 72>& seed) {
        for (uint32_t lane = 0; lane < lanes; ++lane) {
            for (uint32_t i = 0; i < 2; ++i) {
                std::memcpy(seed.data() + 64, &i, 4);
                std::memcpy(seed.data() + 68, &lane, 4);
                auto& block = blocks[lane * 4 * segment + i];
                expand(seed, {reinterpret_cast<uint8_t*>(block.data()), sizeof(block)});
            }
        }
    }
    void fill_segment(uint32_t pass, uint32_t slice, uint32_t lane) {
        const auto width = segment * 4;
        const bool first = !pass && !slice;
        const bool indexed = type == independent || (type == hybrid && !pass && slice < 2);
        Block counter{pass, lane, slice, blocks.size(), passes, type};
        Block addresses{};
        static constexpr Block zero{};
        for (uint32_t i = first ? 2 : 0; i < segment; ++i) {
            const auto col = slice * segment + i;
            const auto& prev = blocks[lane * width + (col ? col - 1 : width - 1)];
            if (indexed && (i % 128 == 0 || !counter[6])) {
                ++counter[6];
                fill_block(addresses, zero, counter, false);
                fill_block(addresses, zero, addresses, false);
            }
            const Word j = indexed ? addresses[i % 128] : prev[0];
            const auto other = first ? lane : uint32_t(j >> 32) % lanes;
            // RFC 9106 section 3.4.2. Cross-lane references exclude the
            // entire current slice, even when lanes execute sequentially.
            const auto completed = pass ? 3 * segment : slice * segment;
            const auto area = other == lane ? completed + i - 1 : completed - (i == 0);
            const Word x = (Word(uint32_t(j)) * uint32_t(j)) >> 32;
            const auto offset = area - 1 - uint32_t((area * x) >> 32);
            const auto start = pass ? (slice + 1) * segment : 0;
            const auto& ref = blocks[other * width + (start + offset) % width];
            fill_block(blocks[lane * width + col], prev, ref, pass != 0);
        }
    }
    void derive(std::span<uint8_t> result) {
        for (uint32_t pass = 0; pass < passes; ++pass)
            for (uint32_t slice = 0; slice < 4; ++slice)
                for (uint32_t lane = 0; lane < lanes; ++lane)
                    fill_segment(pass, slice, lane);
        auto& last = blocks.back();
        for (size_t i = 4 * segment - 1; i < blocks.size() - 1; i += 4 * segment)
            for (size_t j = 0; j < last.size(); ++j)
                last[j] ^= blocks[i][j];
        expand({reinterpret_cast<const uint8_t*>(last.data()), sizeof(last)}, result);
    }
};

} // namespace

HAP_STD(crypto,Blake2b) {
    auto size = count(a);
    require(size >= 1 && size <= 64, "invalid BLAKE2b length");
    Blake2b h(size);
    h.update(input(b));
    Bytes digest(size);
    h.finish(digest);
    return output(std::move(digest));
}

HAP_STD(crypto,Argon2Fill) {
    const auto initial = input(b);
    const auto type = count(field(a, "variant")), lanes = count(field(a, "lanes"));
    const auto memory = count(field(a, "memoryKiB")), passes = count(field(a, "passes"));
    const auto size = count(field(a, "length"));
    // Recheck the bounds required for matrix allocation and indexing at the native boundary.
    require(initial.size() == 64 && type <= hybrid && lanes && lanes <= 0xffffff && memory >= 8 * lanes &&
                memory <= 2 * 1024 * 1024 && passes && passes <= 1024 && size >= 4 && size <= 65536,
            "invalid Argon2 parameters");
    std::array<uint8_t, 72> seed;
    Wipe wipe{seed.data(), seed.size()};
    std::copy(initial.begin(), initial.end(), seed.begin());
    const auto segment = memory / (4 * lanes);
    Matrix matrix{static_cast<Variant>(type), uint32_t(passes), uint32_t(lanes), uint32_t(segment),
                  std::vector<Block>(segment * 4 * lanes)};
    matrix.initialize(seed);
    Bytes result(size);
    matrix.derive(result);
    return output(std::move(result));
}
} // namespace hap::rt::lib

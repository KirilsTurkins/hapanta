#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace hap::rt::compression {
using View = std::string_view;
struct Invalid {};
struct Limit {};
inline void check(bool valid) {
    if (!valid)
        throw Invalid{};
}
inline unsigned octet(char c) {
    return static_cast<unsigned char>(c);
}
struct Reader {
    View data;
    View take(size_t n) {
        check(n <= data.size());
        auto part = data.substr(0, n);
        data.remove_prefix(n);
        return part;
    }
    unsigned byte() {
        return octet(take(1)[0]);
    }
    uint64_t little(unsigned n) {
        uint64_t x = 0;
        for (unsigned i = 0; i < n; ++i)
            x |= uint64_t(byte()) << (8 * i);
        return x;
    }
};
inline void little(std::string& out, uint64_t x, unsigned n) {
    for (unsigned i = 0; i < n; ++i)
        out += static_cast<char>(x >> (8 * i));
}
struct Bits {
    Reader& in;
    unsigned bits = 0, left = 0;
    unsigned read(unsigned n) {
        unsigned result = 0;
        for (unsigned i = 0; i < n;) {
            if (!left) {
                bits = in.byte();
                left = 8;
            }
            auto width = std::min(n - i, left);
            result |= (bits & ((1u << width) - 1)) << i;
            bits >>= width;
            left -= width;
            i += width;
        }
        return result;
    }
    void align(bool zero = true) {
        check(!zero || !bits);
        bits = left = 0;
    }
};
struct Writer {
    std::string data;
    unsigned pending = 0;
    void put(uint64_t x, unsigned n) {
        while (n) {
            if (!pending)
                data += '\0';
            auto k = std::min(n, 8 - pending);
            data.back() |= static_cast<char>((x & ((1u << k) - 1)) << pending);
            pending = (pending + k) % 8;
            x >>= k;
            n -= k;
        }
    }
};
struct Output {
    std::string data;
    size_t limit;
    void room(size_t n) const {
        if (n > limit - data.size())
            throw Limit{};
    }
    void append(View s) {
        room(s.size());
        data += s;
    }
    void repeat(size_t n, char c) {
        room(n);
        data.append(n, c);
    }
    // The match may cross from dictionary into output, then overlap itself.
    void copy(size_t n, size_t distance, size_t history, View dictionary = {}) {
        check(distance && distance <= history + dictionary.size());
        room(n);
        if (distance > history) {
            auto tail = distance - history;
            auto k = std::min(tail, n);
            data += dictionary.substr(dictionary.size() - tail, k);
            n -= k;
        }
        for (size_t i = 0; i < n; ++i)
            data += data[data.size() - distance];
    }
};
// Canonical codes, in increasing length and symbol order.
struct Tree {
    std::array<unsigned, 16> count{};
    std::vector<unsigned> symbols;
    unsigned depth = 0;
    static Tree single(unsigned value) {
        Tree tree;
        tree.symbols.push_back(value);
        return tree;
    }
    explicit Tree(const std::vector<unsigned>& lengths = {}, bool allow_single = false) {
        for (auto n : lengths)
            if (n) {
                check(n <= 15);
                ++count[n];
                depth = std::max(depth, n);
            }
        unsigned space = 1;
        for (unsigned n = 1; n <= depth; ++n) {
            space *= 2;
            check(count[n] <= space);
            space -= count[n];
            for (unsigned i = 0; i < lengths.size(); ++i)
                if (lengths[i] == n)
                    symbols.push_back(i);
        }
        check(!depth || !space || (allow_single && depth == 1));
    }
    unsigned read(Bits& bits) const {
        check(!symbols.empty());
        if (!depth)
            return symbols.front();
        unsigned code = 0, start = 0;
        for (unsigned n = 1; n <= depth; ++n) {
            code = 2 * code + bits.read(1);
            if (code < count[n])
                return symbols[start + code];
            code -= count[n];
            start += count[n];
        }
        throw Invalid{};
    }
};
inline uint32_t crc32(View data) {
    static constexpr auto table = [] {
        std::array<uint32_t, 256> result{};
        for (unsigned i = 0; i < 256; ++i) {
            auto r = i;
            for (int j = 0; j < 8; ++j)
                r = (r >> 1) ^ ((r & 1) ? 0xedb88320u : 0u);
            result[i] = r;
        }
        return result;
    }();
    uint32_t state = 0xffffffffu;
    for (unsigned char c : data)
        state = (state >> 8) ^ table[(state ^ c) & 255];
    return ~state;
}
struct Part {
    std::string data;
    size_t used;
};
std::string deflate(View, View, bool sync = false);
Part inflate(View, View, size_t, size_t);
std::string zstandard(View, View);
Part unzstd(View, View, size_t, size_t);
uint32_t xxh(View);
std::string brotli(View, View);
std::string unbrotli(View, View, size_t, bool);
} // namespace hap::rt::compression

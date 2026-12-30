#include "compression/stream.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace hap::rt::compression {
namespace {
// RFC 1951 sends Huffman codes high bit first, everything else low bit
// first. Precompute the bit order once for all fixed codes.
constexpr unsigned reverse(unsigned x, unsigned count) {
    unsigned code = 0;
    for (; count; --count, x >>= 1)
        code = (code << 1) | (x & 1);
    return code;
}
struct Code {
    unsigned bits, width;
};
constexpr auto alphabet = [] {
    std::array<Code, 288> entries{};
    for (unsigned i = 0; i < entries.size(); ++i) {
        if (i < 144)
            entries[i] = {reverse(48 + i, 8), 8};
        else if (i < 256)
            entries[i] = {reverse(400 + i - 144, 9), 9};
        else if (i < 280)
            entries[i] = {reverse(i - 256, 7), 7};
        else
            entries[i] = {reverse(192 + i - 280, 8), 8};
    }
    return entries;
}();
constexpr std::array<unsigned, 29> lengths{3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                           31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr auto length_codes = [] {
    std::array<unsigned, 259> result{};
    for (unsigned i = 3, index = 0; i <= 258; ++i) {
        if (index + 1 < lengths.size() && i == lengths[index + 1])
            ++index;
        result[i] = index;
    }
    return result;
}();
struct Fixed {
    std::string bytes;
    unsigned bits = 0, pending = 0;
    void put(unsigned value, unsigned count) {
        bits |= value << pending;
        pending += count;
        while (pending >= 8) {
            bytes += static_cast<char>(bits);
            bits >>= 8;
            pending -= 8;
        }
    }
    void symbol(unsigned i) {
        auto [code, width] = alphabet[i];
        put(code, width);
    }
    void match(unsigned length, unsigned distance) {
        auto code = length_codes[length];
        symbol(257 + code);
        if (code >= 8 && code != 28)
            put(length - lengths[code], code / 4 - 1);
        auto n = distance - 1;
        if (n < 4) {
            put(reverse(n, 5), 5);
            return;
        }
        auto extra = std::bit_width(n) - 2;
        put(reverse(2 * extra + (n >> extra), 5), 5);
        put(n & ((1u << extra) - 1), extra);
    }
    void finish(bool sync) {
        symbol(256);
        // RFC 7692 omits the four length bytes of the empty stored block.
        if (sync)
            put(0, 3);
        if (pending)
            bytes += static_cast<char>(bits);
    }
};
void stored(std::string& bytes, std::string_view data) {
    do {
        auto n = std::min<size_t>(data.size(), 65535);
        bytes += data.size() == n ? '\1' : '\0';
        for (auto k : {n, 65535 - n}) {
            bytes += static_cast<char>(k);
            bytes += static_cast<char>(k >> 8);
        }
        bytes.append(data.substr(0, n));
        data.remove_prefix(n);
    } while (!data.empty());
}
} // namespace
std::string deflate(View input, View dictionary, bool sync) {
    if (input.size() > 0x7fffffffu)
        throw std::length_error("DEFLATE input too large");
    Fixed out;
    out.bytes.reserve(18 + input.size());
    if (dictionary.size() > 32768)
        dictionary.remove_prefix(dictionary.size() - 32768);
    std::string joined;
    if (!dictionary.empty())
        joined = std::string(dictionary).append(input);
    View source = dictionary.empty() ? input : View(joined);
    out.put(sync ? 2 : 3, 3); // fixed Huffman block
    // At most one comparison chain per position. Highly repetitive data
    // advances by the entire match. Noise falls back to stored blocks.
    auto data = reinterpret_cast<const unsigned char*>(source.data());
    auto size = static_cast<unsigned>(source.size());
    std::vector<unsigned> previous(size < 1024 ? 512 : 32768, std::numeric_limits<unsigned>::max());
    auto mask = static_cast<unsigned>(previous.size() - 1);
    auto slot = [&](unsigned i) -> unsigned& {
        unsigned key = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2];
        return previous[((key * 2654435761u) >> 17) & mask];
    };
    for (unsigned i = 0; i < dictionary.size() && i + 3 <= size; ++i)
        slot(i) = i;
    for (unsigned i = static_cast<unsigned>(dictionary.size()); i < size;) {
        if (i + 3 <= size) {
            auto& at = slot(i);
            auto earlier = at;
            at = i;
            if (earlier < i && i - earlier <= 32768) {
                unsigned n = 0, cap = std::min(258u, size - i);
                while (n < cap && data[earlier + n] == data[i + n])
                    ++n;
                if (n >= 4 || (n == 3 && i - earlier <= 4096)) {
                    out.match(n, i - earlier);
                    i += n;
                    if (i + 2 <= size)
                        slot(i - 1) = i - 1;
                    continue;
                }
            }
        }
        out.symbol(data[i++]);
    }
    out.finish(sync);
    if (sync)
        return std::move(out.bytes);
    if (out.bytes.size() > input.size() + 5 * ((input.size() + 65534) / 65535)) {
        out.bytes.clear();
        stored(out.bytes, input);
    }
    return std::move(out.bytes);
}
namespace {
struct Codes {
    Tree literal, distance;
};
Codes fixed_codes() {
    std::vector<unsigned> lit;
    for (auto code : alphabet)
        lit.push_back(code.width);
    return {Tree(lit), Tree(std::vector<unsigned>(32, 5))};
}
Codes dynamic_codes(Bits& bits) {
    auto literals = 257 + bits.read(5);
    auto distances = 1 + bits.read(5);
    auto count = 4 + bits.read(4);
    check(literals <= 286);
    constexpr unsigned order[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    std::vector<unsigned> widths(19);
    for (unsigned i = 0; i < count; ++i)
        widths[order[i]] = bits.read(3);
    Tree codes(widths);
    widths.clear();
    while (widths.size() < literals + distances) {
        auto code = codes.read(bits);
        if (code < 16)
            widths.push_back(code);
        else {
            check(code != 16 || !widths.empty());
            auto n = code == 16 ? 3 + bits.read(2) : code == 17 ? 3 + bits.read(3) : 11 + bits.read(7);
            check(n <= literals + distances - widths.size());
            unsigned value = code == 16 ? widths.back() : 0;
            widths.insert(widths.end(), n, value);
        }
    }
    check(widths[256] != 0);
    Tree dist({widths.begin() + literals, widths.end()}, true);
    widths.resize(literals);
    return {Tree(widths, true), std::move(dist)};
}
void block(Bits& bits, Output& out, const Codes& codes, size_t start, size_t window, View dictionary) {
    for (;;) {
        auto symbol = codes.literal.read(bits);
        if (symbol < 256) {
            out.repeat(1, static_cast<char>(symbol));
            continue;
        }
        if (symbol == 256)
            return;
        check(symbol <= 285);
        auto k = symbol - 257;
        auto n = lengths[k] + bits.read(k < 8 || k == 28 ? 0 : k / 4 - 1);
        auto d = codes.distance.read(bits);
        check(d < 30);
        auto extra = d < 4 ? 0 : d / 2 - 1;
        auto distance = d < 4 ? d + 1 : 1 + ((2 + (d & 1)) << extra) + bits.read(extra);
        check(distance <= window);
        out.copy(n, distance, out.data.size() - start, dictionary);
    }
}
} // namespace
Part inflate(View input, View dictionary, size_t window, size_t limit) {
    Reader in{input};
    Output out{{}, limit};
    static const Codes fixed = fixed_codes();
    check(window <= 32768);
    Bits bits{in};
    bool final_block;
    do {
        final_block = bits.read(1) != 0;
        auto type = bits.read(2);
        if (type == 0) {
            bits.align(false);
            auto n = in.little(2);
            check((n ^ in.little(2)) == 65535);
            out.append(in.take(n));
        } else if (type == 1)
            block(bits, out, fixed, 0, window, dictionary);
        else if (type == 2)
            block(bits, out, dynamic_codes(bits), 0, window, dictionary);
        else
            throw Invalid{};
    } while (!final_block);
    return {std::move(out.data), input.size() - in.data.size()};
}
} // namespace hap::rt::compression
